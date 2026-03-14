#ifndef YT_DLP_BRIDGE_H
#define YT_DLP_BRIDGE_H

#include "DownloadTask.h"
#include <string>
#include <atomic>
#include <functional>

class YtDlpBridge {
public:
    YtDlpBridge(const std::string& id, const std::string& url,
                const std::string& outputDir, ProgressCallback cb);
    void start();
    void cancel();
    static bool isAvailable();
    static std::string ytDlpPath();

private:
    void parseProgressLine(const std::string& line);
    std::string id_, url_, outputDir_;
    ProgressCallback progressCb_;
    std::atomic<bool> cancelled_{false};
    FILE* process_ = nullptr;
};

#endif // YT_DLP_BRIDGE_H
