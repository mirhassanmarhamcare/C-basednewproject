#pragma once
#include "DownloadTask.h"
#include "HlsEngine.h"
#include "YtDlpBridge.h"
#include <string>
#include <map>
#include <vector>
#include <memory>
#include <mutex>
#include <functional>

// ─── Queue Config ─────────────────────────────────────────────────────────────

struct QueueConfig {
    int  maxConcurrentDownloads   = 3;    // IDM default is 3 simultaneous
    int  connectionsPerDownload   = 8;    // IDM default is 8 chunks per file
    int  maxRetriesPerDownload    = 5;
    int  retryDelaySeconds        = 5;
    bool autoStartQueued          = true;
    std::string defaultDownloadDir;       // e.g. C:\Users\...\Downloads
};

// ─── Download Manager ─────────────────────────────────────────────────────────

class DownloadManager {
public:
    explicit DownloadManager(QueueConfig config = {});
    ~DownloadManager();

    // Add a new download — returns download ID
    std::string addDownload(
        const std::string& url,
        const std::string& filename = "",     // empty = auto-detect from URL/headers
        const std::string& outputDir = ""     // empty = use default dir
    );

    // Control individual downloads
    bool pauseDownload(const std::string& id);
    bool resumeDownload(const std::string& id);
    bool cancelDownload(const std::string& id);
    bool removeDownload(const std::string& id, bool deleteFile = false);

    // Queue controls
    void pauseAll();
    void resumeAll();
    void cancelAll();

    // Query
    std::vector<std::string>      getAllIds()    const;
    DownloadStatus                getStatus(const std::string& id)  const;
    std::shared_ptr<DownloadTask> getTask(const std::string& id)    const;

    // Set a global progress callback (fires for all downloads)
    void setProgressCallback(ProgressCallback cb);

    // Config
    void setConfig(const QueueConfig& cfg);
    QueueConfig getConfig() const { return config_; }

private:
    void  scheduleNext();          // start next queued item if slot available
    int   activeCount()    const;  // how many are currently Downloading
    std::string generateId() const;

    QueueConfig config_;
    mutable std::mutex mutex_;

    std::map<std::string, std::shared_ptr<DownloadTask>> tasks_;
    std::map<std::string, std::shared_ptr<HlsEngine>> hlsEngines_;
    std::map<std::string, std::shared_ptr<YtDlpBridge>> ytdlpBridges_;
    std::vector<std::string> orderedIds_;   // preserves insertion order

    ProgressCallback globalCb_;
};
