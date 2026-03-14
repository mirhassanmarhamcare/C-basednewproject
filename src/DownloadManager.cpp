#include "DownloadManager.h"
#include "StreamDetector.h"
#include <curl/curl.h>
#include <filesystem>
#include <algorithm>
#include <random>
#include <sstream>
#include <iomanip>
#include <iostream>
#include <chrono>

namespace fs = std::filesystem;

// ─── DownloadManager ──────────────────────────────────────────────────────────

DownloadManager::DownloadManager(QueueConfig config)
    : config_(std::move(config))
{
    // Set default download dir if not specified
    if (config_.defaultDownloadDir.empty()) {
#ifdef _WIN32
        const char* home = std::getenv("USERPROFILE");
        config_.defaultDownloadDir = home
            ? std::string(home) + "\\Downloads"
            : "C:\\Downloads";
#else
        const char* home = std::getenv("HOME");
        config_.defaultDownloadDir = home
            ? std::string(home) + "/Downloads"
            : "/tmp/downloads";
#endif
    }

    curl_global_init(CURL_GLOBAL_DEFAULT);
    std::cout << "[NexusDM] Manager ready. Default dir: "
              << config_.defaultDownloadDir << "\n";
}

DownloadManager::~DownloadManager() {
    cancelAll();
    curl_global_cleanup();
}

// ─── addDownload ──────────────────────────────────────────────────────────────

std::string DownloadManager::addDownload(
    const std::string& url,
    const std::string& filename,
    const std::string& outputDir)
{
    std::lock_guard<std::mutex> lock(mutex_);

    std::string id      = generateId();
    std::string dir     = outputDir.empty()  ? config_.defaultDownloadDir : outputDir;
    std::string fname   = filename;   // may be empty — DownloadTask will detect

    // Wrap progress callback to also call global callback
    ProgressCallback cb = [this, id](const DownloadProgress& p) {
        if (globalCb_) globalCb_(p);
        // Auto-schedule next when a download completes
        if (p.status == DownloadStatus::Completed ||
            p.status == DownloadStatus::Failed    ||
            p.status == DownloadStatus::Cancelled)
        {
            scheduleNext();
        }
    };

    auto task = std::make_shared<DownloadTask>(
        id, url, dir, fname, config_.connectionsPerDownload, cb
    );

    tasks_[id] = task;
    orderedIds_.push_back(id);

    std::cout << "[NexusDM] Queued: " << url << "  id=" << id << "\n";

    // Smart Routing: Detect stream type after queuing
    std::thread([this, id, url, dir, fname, cb]() {
        StreamInfo info = StreamDetector::detect(url);
        std::lock_guard<std::mutex> lock(mutex_);
        
        auto it = tasks_.find(id);
        if (it == tasks_.end()) return;

        if (info.type == StreamType::HLS) {
            std::cout << "[NexusDM] Routing to HLS Engine: " << id << "\n";
            auto hls = std::make_shared<HlsEngine>(id, info.finalUrl, dir, fname.empty() ? "video.mp4" : fname, [cb](const DownloadProgress& p) {
                cb(p);
            });
            hlsEngines_[id] = hls;
            // Mark task as Downloading immediately or handle start differently
            std::thread([hls]() { hls->start(); }).detach();
        } 
        else if (info.type == StreamType::YtDlp) {
            std::cout << "[NexusDM] Routing to yt-dlp Bridge: " << id << "\n";
            auto ytdlp = std::make_shared<YtDlpBridge>(id, info.finalUrl, dir, [cb](const DownloadProgress& p) {
                cb(p);
            });
            ytdlpBridges_[id] = ytdlp;
            std::thread([ytdlp]() { ytdlp->start(); }).detach();
        }
        else {
            // DirectFile or fallback
            if (config_.autoStartQueued) scheduleNext();
        }
    }).detach();

    return id;
}

// ─── scheduleNext ────────────────────────────────────────────────────────────
// IDM-style: always keep maxConcurrentDownloads slots filled

void DownloadManager::scheduleNext() {
    // This may be called from callback threads, so re-lock carefully
    int slots = config_.maxConcurrentDownloads - activeCount();
    if (slots <= 0) return;

    for (auto& id : orderedIds_) {
        if (slots <= 0) break;
        auto it = tasks_.find(id);
        if (it == tasks_.end()) continue;
        auto& task = it->second;
        if (task->getStatus() == DownloadStatus::Queued) {
            // Start in detached thread so manager doesn't block
            auto taskPtr = task;
            std::thread([taskPtr]() {
                taskPtr->start();
            }).detach();
            --slots;
        }
    }
}

int DownloadManager::activeCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    int count = 0;
    for (auto& [id, task] : tasks_) {
        auto s = task->getStatus();
        if (s == DownloadStatus::Downloading ||
            s == DownloadStatus::Connecting  ||
            s == DownloadStatus::Merging)
            ++count;
    }
    // These are always "active" if they exist
    count += (int)hlsEngines_.size();
    count += (int)ytdlpBridges_.size();
    return count;
}

// ─── Control ─────────────────────────────────────────────────────────────────

bool DownloadManager::pauseDownload(const std::string& id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = tasks_.find(id);
    if (it == tasks_.end()) return false;
    it->second->pause();
    return true;
}

bool DownloadManager::resumeDownload(const std::string& id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = tasks_.find(id);
    if (it == tasks_.end()) return false;
    it->second->resume();
    return true;
}

bool DownloadManager::cancelDownload(const std::string& id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = tasks_.find(id);
    if (it == tasks_.end()) return false;
    it->second->cancel();
    auto hIt = hlsEngines_.find(id);
    if (hIt != hlsEngines_.end()) hIt->second->cancel();
    auto yIt = ytdlpBridges_.find(id);
    if (yIt != ytdlpBridges_.end()) yIt->second->cancel();
    return true;
}

bool DownloadManager::removeDownload(const std::string& id, bool deleteFile) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = tasks_.find(id);
    if (it == tasks_.end()) return false;
    it->second->cancel();
    hlsEngines_.erase(id);
    ytdlpBridges_.erase(id);

    if (deleteFile) {
        auto path = it->second->getOutputPath();
        std::error_code ec;
        fs::remove(fs::path(path), ec);
    }
    tasks_.erase(it);
    orderedIds_.erase(std::remove(orderedIds_.begin(), orderedIds_.end(), id),
                      orderedIds_.end());
    return true;
}

void DownloadManager::pauseAll() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& [id, task] : tasks_) task->pause();
}

void DownloadManager::resumeAll() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& [id, task] : tasks_) task->resume();
    scheduleNext();
}

void DownloadManager::cancelAll() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& [id, task] : tasks_) task->cancel();
    for (auto& [id, engine] : hlsEngines_) engine->cancel();
    for (auto& [id, bridge] : ytdlpBridges_) bridge->cancel();
}

// ─── Query ────────────────────────────────────────────────────────────────────

std::vector<std::string> DownloadManager::getAllIds() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return orderedIds_;
}

DownloadStatus DownloadManager::getStatus(const std::string& id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (hlsEngines_.find(id) != hlsEngines_.end()) return DownloadStatus::Downloading;
    if (ytdlpBridges_.find(id) != ytdlpBridges_.end()) return DownloadStatus::Downloading;

    auto it = tasks_.find(id);
    return it != tasks_.end() ? it->second->getStatus() : DownloadStatus::Failed;
}

std::shared_ptr<DownloadTask> DownloadManager::getTask(const std::string& id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = tasks_.find(id);
    return it != tasks_.end() ? it->second : nullptr;
}

void DownloadManager::setProgressCallback(ProgressCallback cb) {
    std::lock_guard<std::mutex> lock(mutex_);
    globalCb_ = std::move(cb);
}

void DownloadManager::setConfig(const QueueConfig& cfg) {
    std::lock_guard<std::mutex> lock(mutex_);
    config_ = cfg;
}

// ─── generateId ──────────────────────────────────────────────────────────────

std::string DownloadManager::generateId() const {
    // Simple UUID v4-style ID
    static std::mt19937_64 rng(std::chrono::steady_clock::now().time_since_epoch().count());
    std::uniform_int_distribution<uint64_t> dist;
    uint64_t a = dist(rng);
    uint64_t b = dist(rng);
    // version 4 bits
    a = (a & 0xFFFFFFFFFFFF0FFFULL) | 0x0000000000004000ULL;
    b = (b & 0x3FFFFFFFFFFFFFFFULL) | 0x8000000000000000ULL;

    std::ostringstream ss;
    ss << std::hex << std::setfill('0')
       << std::setw(8)  << ((a >> 32) & 0xFFFFFFFF) << '-'
       << std::setw(4)  << ((a >> 16) & 0xFFFF)     << '-'
       << std::setw(4)  << (a & 0xFFFF)              << '-'
       << std::setw(4)  << ((b >> 48) & 0xFFFF)      << '-'
       << std::setw(12) << (b & 0xFFFFFFFFFFFFULL);
    return ss.str();
}