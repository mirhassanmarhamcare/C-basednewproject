#include "DownloadTask.h"
#include "HttpUtils.h"
#include <curl/curl.h>
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <filesystem>
#include <numeric>
#include <thread>
#include <chrono>

namespace fs = std::filesystem;

// ─── libcurl write callback ───────────────────────────────────────────────────

struct ChunkWriteContext {
    std::ofstream*          file;
    DownloadTask*           task;
    Chunk*                  chunk;
    std::atomic<bool>*      paused;
    std::atomic<bool>*      cancelled;
};

static size_t curlWriteCallback(void* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* ctx  = static_cast<ChunkWriteContext*>(userdata);
    size_t bytes = size * nmemb;

    // Handle pause: spin-wait (checked every 100ms by libcurl progress callback)
    while (ctx->paused->load() && !ctx->cancelled->load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    if (ctx->cancelled->load()) return 0; // returning 0 aborts transfer

    ctx->file->write(static_cast<char*>(ptr), bytes);
    ctx->chunk->downloaded += bytes;

    // Notify task of new bytes for global counter & speed
    ctx->task->updateSpeed(bytes);  // exposed via friend or public method below

    return bytes;
}

// ─── DownloadTask ─────────────────────────────────────────────────────────────

DownloadTask::DownloadTask(
    const std::string& id,
    const std::string& url,
    const std::string& outputDir,
    const std::string& filename,
    int numConnections,
    ProgressCallback cb
)
    : id_(id), url_(url), outputDir_(outputDir),
      filename_(filename), numConnections_(numConnections),
      progressCb_(cb)
{
    // Ensure temp dir exists
    fs::create_directories(outputDir_);
}

DownloadTask::~DownloadTask() {
    cancel();
    for (auto& t : workerThreads_) if (t.joinable()) t.join();
    if (progressThread_.joinable()) progressThread_.join();
}

// ─── Public control ───────────────────────────────────────────────────────────

void DownloadTask::start() {
    if (status_.load() != DownloadStatus::Queued) return;

    setStatus(DownloadStatus::Connecting);

    // Step 1: HEAD request — get file size, check range support
    if (!fetchFileInfo()) {
        setStatus(DownloadStatus::Failed);
        return;
    }

    // Step 2: Decide how many connections to actually use
    // IDM logic: if server doesn't support ranges → 1 connection
    if (!acceptsRanges_) {
        std::cout << "[NexusDM] Server doesn't support ranges. Single connection.\n";
        numConnections_ = 1;
    }

    // Step 3: Build chunks
    buildChunks();

    setStatus(DownloadStatus::Downloading);

    // Step 4: Launch progress reporter
    progressThread_ = std::thread(&DownloadTask::progressLoop, this);

    // Step 5: Launch one thread per chunk (IDM multi-part)
    workerThreads_.reserve(chunks_.size());
    for (auto& chunk : chunks_) {
        workerThreads_.emplace_back([this, &chunk]() {
            downloadChunk(chunk);
        });
    }

    // Step 6: Wait for all chunks
    for (auto& t : workerThreads_) if (t.joinable()) t.join();

    if (cancelled_.load()) {
        setStatus(DownloadStatus::Cancelled);
        cleanupTempFiles();
        return;
    }

    // Check all chunks completed
    bool allDone = std::all_of(chunks_.begin(), chunks_.end(),
                               [](const Chunk& c){ return c.completed; });

    if (!allDone) {
        setStatus(DownloadStatus::Failed);
        return;
    }

    // Step 7: Merge
    setStatus(DownloadStatus::Merging);
    mergeChunks();
    cleanupTempFiles();
    setStatus(DownloadStatus::Completed);
}

void DownloadTask::pause() {
    if (status_.load() == DownloadStatus::Downloading) {
        paused_.store(true);
        setStatus(DownloadStatus::Paused);
        std::cout << "[NexusDM] Paused: " << filename_ << "\n";
    }
}

void DownloadTask::resume() {
    if (status_.load() == DownloadStatus::Paused) {
        paused_.store(false);
        setStatus(DownloadStatus::Downloading);
        std::cout << "[NexusDM] Resumed: " << filename_ << "\n";
    }
}

void DownloadTask::cancel() {
    cancelled_.store(true);
    paused_.store(false); // unblock any paused writers
}

std::string DownloadTask::getOutputPath() const {
    return outputDir_ + "/" + filename_;
}

// ─── fetchFileInfo ─────────────────────────────────────────────────────────────

bool DownloadTask::fetchFileInfo() {
    FileInfo info;
    if (!HttpUtils::getFileInfo(url_, info)) {
        std::cerr << "[NexusDM] HEAD request failed for: " << url_ << "\n";
        return false;
    }

    fileSize_      = info.fileSize;
    acceptsRanges_ = info.acceptsRanges;

    // Auto-detect filename if not specified
    if (filename_.empty()) {
        if (!info.filename.empty())
            filename_ = HttpUtils::sanitizeFilename(info.filename);
        else
            filename_ = HttpUtils::sanitizeFilename(
                            HttpUtils::filenameFromUrl(url_));
        if (filename_.empty()) filename_ = "download_" + id_;
    }

    // Resolve output path (avoid overwriting existing files)
    filename_ = fs::path(
        HttpUtils::resolveOutputPath(outputDir_, filename_)
    ).filename().string();

    std::cout << "[NexusDM] File: " << filename_
              << "  Size: " << HttpUtils::formatBytes(fileSize_)
              << "  Ranges: " << (acceptsRanges_ ? "yes" : "no") << "\n";
    return true;
}

// ─── buildChunks ──────────────────────────────────────────────────────────────

void DownloadTask::buildChunks() {
    chunks_.clear();

    if (fileSize_ == 0 || !acceptsRanges_) {
        // Single chunk — download whole file
        Chunk c;
        c.id           = 0;
        c.startByte    = 0;
        c.endByte      = fileSize_ > 0 ? fileSize_ - 1 : 0;
        c.downloaded   = 0;
        c.completed    = false;
        c.tempFilePath = makeTempPath(0);
        chunks_.push_back(c);
        return;
    }

    // IDM-style: split into N equal chunks
    size_t chunkSize = fileSize_ / numConnections_;
    for (int i = 0; i < numConnections_; ++i) {
        Chunk c;
        c.id         = i;
        c.startByte  = i * chunkSize;
        c.endByte    = (i == numConnections_ - 1)
                        ? fileSize_ - 1
                        : (i + 1) * chunkSize - 1;
        c.downloaded = 0;
        c.completed  = false;
        c.tempFilePath = makeTempPath(i);
        chunks_.push_back(c);
    }

    std::cout << "[NexusDM] Split into " << chunks_.size() << " chunks of ~"
              << HttpUtils::formatBytes(chunkSize) << "\n";
}

// ─── downloadChunk ────────────────────────────────────────────────────────────

void DownloadTask::downloadChunk(Chunk& chunk) {
    // Open temp file (append mode for resume)
    std::ofstream file(chunk.tempFilePath,
        std::ios::binary | (chunk.downloaded > 0 ? std::ios::app : std::ios::trunc));

    if (!file.is_open()) {
        std::cerr << "[NexusDM] Cannot open temp file: " << chunk.tempFilePath << "\n";
        return;
    }

    CURL* curl = curl_easy_init();
    if (!curl) return;

    ChunkWriteContext ctx{ &file, this, &chunk, &paused_, &cancelled_ };

    // Range header: "bytes=start-end"
    std::string rangeStr;
    if (acceptsRanges_ && fileSize_ > 0) {
        size_t resumeFrom = chunk.startByte + chunk.downloaded;
        rangeStr = std::to_string(resumeFrom) + "-" + std::to_string(chunk.endByte);
        curl_easy_setopt(curl, CURLOPT_RANGE, rangeStr.c_str());
    }

    curl_easy_setopt(curl, CURLOPT_URL,            url_.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION,  curlWriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA,      &ctx);
    curl_easy_setopt(curl, CURLOPT_USERAGENT,      HttpUtils::getUserAgent().c_str());
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS,      5L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 30L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 30L);   // stall detection
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 100L); // < 100 B/s for 30s = fail
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_SSL_OPTIONS,    CURLSSLOPT_NATIVE_CA);

    // Retry logic (IDM retries each chunk up to 5 times)
    int retries = 0;
    const int maxRetries = 5;

    while (retries <= maxRetries) {
        CURLcode res = curl_easy_perform(curl);

        if (res == CURLE_OK) {
            long httpCode = 0;
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
            if (httpCode == 200 || httpCode == 206) {
                chunk.completed = true;
                std::cout << "[NexusDM] Chunk " << chunk.id << " done\n";
                break;
            }
            std::cerr << "[NexusDM] Chunk " << chunk.id
                      << " HTTP " << httpCode << " retry " << retries << "\n";
        } else {
            std::cerr << "[NexusDM] Chunk " << chunk.id
                      << " curl error: " << curl_easy_strerror(res)
                      << " retry " << retries << "\n";
        }

        if (cancelled_.load()) break;
        ++retries;
        std::this_thread::sleep_for(std::chrono::seconds(retries * 2));
    }

    curl_easy_cleanup(curl);
    file.close();
}

// ─── mergeChunks ──────────────────────────────────────────────────────────────

void DownloadTask::mergeChunks() {
    std::string outPath = getOutputPath();
    std::ofstream out(outPath, std::ios::binary);
    if (!out.is_open()) {
        std::cerr << "[NexusDM] Cannot create output file: " << outPath << "\n";
        setStatus(DownloadStatus::Failed);
        return;
    }

    for (auto& chunk : chunks_) {
        std::ifstream in(chunk.tempFilePath, std::ios::binary);
        if (!in.is_open()) {
            std::cerr << "[NexusDM] Missing temp file: " << chunk.tempFilePath << "\n";
            setStatus(DownloadStatus::Failed);
            return;
        }
        out << in.rdbuf();
        in.close();
        std::cout << "[NexusDM] Merged chunk " << chunk.id << "\n";
    }

    out.close();
    std::cout << "[NexusDM] Merge complete → " << outPath << "\n";
}

// ─── cleanupTempFiles ────────────────────────────────────────────────────────

void DownloadTask::cleanupTempFiles() {
    for (auto& chunk : chunks_) {
        std::error_code ec;
        fs::remove(chunk.tempFilePath, ec);
    }
}

// ─── Speed & ETA (IDM rolling 5-second window) ────────────────────────────────

void DownloadTask::updateSpeed(size_t newBytes) {
    totalDownloaded_.fetch_add(newBytes);

    std::lock_guard<std::mutex> lock(speedMutex_);
    speedSamples_.push_back({ std::chrono::steady_clock::now(), newBytes });

    // Keep only last 5 seconds
    auto cutoff = std::chrono::steady_clock::now() - std::chrono::seconds(5);
    speedSamples_.erase(
        std::remove_if(speedSamples_.begin(), speedSamples_.end(),
            [&](const SpeedSample& s){ return s.time < cutoff; }),
        speedSamples_.end()
    );

    size_t total = 0;
    for (auto& s : speedSamples_) total += s.bytes;
    currentSpeedBps_ = total / 5.0;
}

double DownloadTask::calcSpeed() {
    std::lock_guard<std::mutex> lock(speedMutex_);
    return currentSpeedBps_;
}

int DownloadTask::calcETA() {
    double speed = calcSpeed();
    if (speed <= 0 || fileSize_ == 0) return -1;
    size_t remaining = fileSize_ - totalDownloaded_.load();
    return static_cast<int>(remaining / speed);
}

// ─── Progress reporter loop ───────────────────────────────────────────────────

void DownloadTask::progressLoop() {
    while (true) {
        auto s = status_.load();
        if (s == DownloadStatus::Completed ||
            s == DownloadStatus::Failed    ||
            s == DownloadStatus::Cancelled) break;

        if (progressCb_) {
            DownloadProgress p;
            p.id           = id_;
            p.status       = s;
            p.totalBytes   = fileSize_;
            p.downloadedBytes = totalDownloaded_.load();
            p.speedBps     = calcSpeed();
            p.etaSeconds   = calcETA();
            p.percent      = fileSize_ > 0
                             ? static_cast<int>(p.downloadedBytes * 100 / fileSize_)
                             : 0;
            // Count active connections
            p.activeConnections = static_cast<int>(
                std::count_if(chunks_.begin(), chunks_.end(),
                    [](const Chunk& c){ return !c.completed; })
            );
            progressCb_(p);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(500)); // 2Hz like IDM
    }
}

// ─── Helpers ─────────────────────────────────────────────────────────────────

void DownloadTask::setStatus(DownloadStatus s) {
    status_.store(s);
}

std::string DownloadTask::makeTempPath(int chunkId) const {
    return outputDir_ + "/.nexus_" + id_ + "_chunk" + std::to_string(chunkId) + ".tmp";
}

std::string DownloadTask::statusToString(DownloadStatus s) {
    switch (s) {
        case DownloadStatus::Queued:      return "Queued";
        case DownloadStatus::Connecting:  return "Connecting";
        case DownloadStatus::Downloading: return "Downloading";
        case DownloadStatus::Merging:     return "Merging";
        case DownloadStatus::Completed:   return "Completed";
        case DownloadStatus::Failed:      return "Failed";
        case DownloadStatus::Paused:      return "Paused";
        case DownloadStatus::Cancelled:   return "Cancelled";
        default:                          return "Unknown";
    }
}
