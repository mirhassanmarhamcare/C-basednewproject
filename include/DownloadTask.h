#pragma once
#include <string>
#include <vector>
#include <atomic>
#include <thread>
#include <mutex>
#include <functional>
#include <chrono>
#include <memory>

// ─── Enums ────────────────────────────────────────────────────────────────────

enum class DownloadStatus {
    Queued,
    Connecting,
    Downloading,
    Merging,
    Completed,
    Failed,
    Paused,
    Cancelled
};

// ─── Chunk ────────────────────────────────────────────────────────────────────

struct Chunk {
    int    id;
    size_t startByte;
    size_t endByte;
    size_t downloaded;   // bytes downloaded so far (for resume)
    bool   completed;

    std::string tempFilePath;
};

// ─── Speed Sample (for rolling average like IDM) ─────────────────────────────

struct SpeedSample {
    std::chrono::steady_clock::time_point time;
    size_t bytes;
};

// ─── Progress Callback ────────────────────────────────────────────────────────

struct DownloadProgress {
    std::string id;
    DownloadStatus status;
    size_t totalBytes;
    size_t downloadedBytes;
    double speedBps;       // bytes per second
    int    etaSeconds;
    int    percent;
    int    activeConnections;
    std::string errorMessage;
};

using ProgressCallback = std::function<void(const DownloadProgress&)>;

// ─── DownloadTask ─────────────────────────────────────────────────────────────

class DownloadTask {
public:
    DownloadTask(
        const std::string& id,
        const std::string& url,
        const std::string& outputDir,
        const std::string& filename,
        int numConnections = 8,
        ProgressCallback cb = nullptr
    );

    ~DownloadTask();

    // Control
    void start();
    void pause();
    void resume();
    void cancel();

    // State
    DownloadStatus getStatus() const { return status_.load(); }
    std::string    getId()     const { return id_; }
    std::string    getUrl()    const { return url_; }
    std::string    getOutputPath() const;
    void           updateSpeed(size_t newBytes);

    // Static helpers
    static std::string statusToString(DownloadStatus s);

private:
    // IDM-style core methods
    bool  fetchFileInfo();                   // HEAD request → size, resumable?
    void  buildChunks();                     // Split file into N chunks
    void  downloadChunk(Chunk& chunk);       // Single chunk download (libcurl)
    void  mergeChunks();                     // Concat all temp files → final
    void  cleanupTempFiles();

    // Speed / ETA calculation (IDM rolling window)
    double calcSpeed();
    int    calcETA();

    // Progress reporter loop (runs in separate thread)
    void  progressLoop();

    // Internal
    void  setStatus(DownloadStatus s);
    std::string makeTempPath(int chunkId) const;

    // ── Fields ──
    std::string id_;
    std::string url_;
    std::string outputDir_;
    std::string filename_;
    int         numConnections_;
    ProgressCallback progressCb_;

    std::atomic<DownloadStatus> status_{ DownloadStatus::Queued };

    size_t fileSize_       = 0;
    bool   acceptsRanges_  = false;

    std::vector<Chunk> chunks_;
    std::vector<std::thread> workerThreads_;
    std::thread progressThread_;

    std::atomic<size_t> totalDownloaded_{ 0 };
    std::atomic<bool>   paused_{ false };
    std::atomic<bool>   cancelled_{ false };

    // Speed rolling window (last 5 seconds like IDM)
    std::mutex speedMutex_;
    std::vector<SpeedSample> speedSamples_;
    double currentSpeedBps_ = 0.0;
};
