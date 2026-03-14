#include "HlsEngine.h"
#include <curl/curl.h>
#include <iostream>
#include <fstream>
#include <sstream>
#include <thread>
#include <mutex>
#include <filesystem>
#include <algorithm>
#include <QCoreApplication>
#include <QDir>

namespace fs = std::filesystem;

static size_t write_string_callback(void* contents, size_t size, size_t nmemb, void* userp) {
    ((std::string*)userp)->append((char*)contents, size * nmemb);
    return size * nmemb;
}

static size_t write_file_callback(void* ptr, size_t size, size_t nmemb, FILE* stream) {
    return fwrite(ptr, size, nmemb, stream);
}

HlsEngine::HlsEngine(const std::string& id, const std::string& m3u8Url,
                     const std::string& outputDir, const std::string& filename,
                     ProgressCallback cb)
    : id_(id), m3u8Url_(m3u8Url), outputDir_(outputDir), filename_(filename), progressCb_(cb) {
    
    tempDir_ = (fs::path(outputDir_) / ("temp_" + id_)).string();
    fs::create_directories(tempDir_);
}

HlsEngine::~HlsEngine() {
    cancel();
}

void HlsEngine::start() {
    if (!fetchPlaylist()) return;
    
    if (!initSegmentUrl_.empty()) {
        downloadSegment(-1, initSegmentUrl_); // -1 for init
    }
    
    downloadSegments();
    
    if (!cancelled_) {
        mergeWithFfmpeg();
        cleanup();
    }
}

void HlsEngine::cancel() {
    cancelled_ = true;
}

bool HlsEngine::fetchPlaylist() {
    CURL* curl = curl_easy_init();
    if (!curl) return false;

    std::string content;
    curl_easy_setopt(curl, CURLOPT_URL, m3u8Url_.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_string_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &content);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);

    CURLcode res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) return false;
    return parsePlaylist(content);
}

bool HlsEngine::parsePlaylist(const std::string& content) {
    std::istringstream stream(content);
    std::string line;
    std::string baseUrl = m3u8Url_.substr(0, m3u8Url_.find_last_of('/') + 1);

    while (std::getline(stream, line)) {
        if (line.empty()) continue;
        if (line[0] == '#') {
            if (line.find("#EXT-X-MAP:URI=") != std::string::npos) {
                size_t start = line.find('\"') + 1;
                size_t end = line.find('\"', start);
                initSegmentUrl_ = resolveUrl(baseUrl, line.substr(start, end - start));
            }
            continue;
        }
        segmentUrls_.push_back(resolveUrl(baseUrl, line));
    }
    return !segmentUrls_.empty();
}

void HlsEngine::downloadSegments() {
    if (segmentUrls_.empty()) return;

    const int maxThreads = 8;
    std::vector<std::thread> threads;
    std::atomic<size_t> nextIdx{0};

    for (int i = 0; i < maxThreads; ++i) {
        threads.emplace_back([this, &nextIdx]() {
            while (!cancelled_) {
                size_t idx = nextIdx.fetch_add(1);
                if (idx >= segmentUrls_.size()) break;
                downloadSegment(idx, segmentUrls_[idx]);
                
                int completed = completedSegments_.fetch_add(1) + 1;
                int progress = (completed * 100) / (int)segmentUrls_.size();
                if (progressCb_) {
                    DownloadProgress dp;
                    dp.id = id_;
                    dp.percent = progress;
                    dp.status = DownloadStatus::Downloading;
                    progressCb_(dp);
                }
            }
        });
    }

    for (auto& t : threads) t.join();
}

void HlsEngine::downloadSegment(int idx, const std::string& url) {
    std::string path;
    if (idx == -1) path = (fs::path(tempDir_) / "init.mp4").string();
    else {
        char buf[32];
        sprintf(buf, "seg_%05d.ts", idx);
        path = (fs::path(tempDir_) / buf).string();
    }

    CURL* curl = curl_easy_init();
    if (!curl) return;

    FILE* fp = fopen(path.c_str(), "wb");
    if (fp) {
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_file_callback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, fp);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_perform(curl);
        fclose(fp);
    }
    curl_easy_cleanup(curl);
}

void HlsEngine::mergeWithFfmpeg() {
    std::string concatPath = (fs::path(tempDir_) / "concat.txt").string();
    std::ofstream ofs(concatPath);
    
    if (!initSegmentUrl_.empty()) {
        ofs << "file 'init.mp4'\n";
    }
    for (size_t i = 0; i < segmentUrls_.size(); ++i) {
        char buf[32];
        sprintf(buf, "seg_%05d.ts", (int)i);
        ofs << "file '" << buf << "'\n";
    }
    ofs.close();

    std::string outPath = (fs::path(outputDir_) / filename_).string();
    
    // Use full path to ffmpeg
    std::string ffmpegPath = "C:/msys64/mingw64/bin/ffmpeg.exe"; // Fallback/Hardcode for this environment
    
    std::stringstream cmd;
    cmd << "\"" << ffmpegPath << "\" -y -f concat -safe 0 -i \"" << concatPath << "\" -c copy -movflags +faststart \"" << outPath << "\"";
    
    std::cout << "[HLS] Executing: " << cmd.str() << std::endl;
    int res = system(cmd.str().c_str());
    if (res != 0) {
        std::cerr << "[HLS] FFmpeg merge failed with code " << res << std::endl;
    }
}

std::string HlsEngine::resolveUrl(const std::string& base, const std::string& rel) {
    if (rel.find("http://") == 0 || rel.find("https://") == 0) return rel;
    if (rel.empty()) return base;
    
    if (rel[0] == '/') {
        // Absolute path on same host
        size_t hostEnd = base.find('/', base.find("//") + 2);
        return base.substr(0, hostEnd) + rel;
    }
    return base + rel;
}

void HlsEngine::cleanup() {
    try {
        fs::remove_all(tempDir_);
    } catch (...) {}
}
