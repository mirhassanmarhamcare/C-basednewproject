#ifndef HLS_ENGINE_H
#define HLS_ENGINE_H

#include "DownloadTask.h"
#include <string>
#include <vector>
#include <functional>
#include <atomic>

class HlsEngine {
public:
    HlsEngine(const std::string& id, const std::string& m3u8Url,
              const std::string& outputDir, const std::string& filename,
              ProgressCallback cb);
    ~HlsEngine();

    void start();
    void cancel();

private:
    bool fetchPlaylist();
    bool parsePlaylist(const std::string& content);
    void downloadSegments();
    void downloadSegment(int idx, const std::string& url);
    void mergeWithFfmpeg();
    std::string resolveUrl(const std::string& base, const std::string& rel);
    void cleanup();

    std::string id_, m3u8Url_, outputDir_, filename_;
    std::vector<std::string> segmentUrls_;
    std::string initSegmentUrl_;
    std::atomic<bool> cancelled_{false};
    std::atomic<int> completedSegments_{0};
    ProgressCallback progressCb_;
    std::string tempDir_;
};

#endif // HLS_ENGINE_H
