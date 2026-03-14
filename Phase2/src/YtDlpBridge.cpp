#include "YtDlpBridge.h"
#include <iostream>
#include <cstdio>
#include <filesystem>
#include <regex>
#include <QCoreApplication>
#include <QFileInfo>
#include <QDir>
#include <QProcessEnvironment>

namespace fs = std::filesystem;

YtDlpBridge::YtDlpBridge(const std::string& id, const std::string& url,
                         const std::string& outputDir, ProgressCallback cb)
    : id_(id), url_(url), outputDir_(outputDir), progressCb_(cb) {}

void YtDlpBridge::start() {
    std::string path = ytDlpPath();
    if (path.empty()) {
        std::cerr << "[YtDlp] Binary not found!" << std::endl;
        return;
    }

    // Command: yt-dlp --newline -o "outputDir/%(title)s.%(ext)s" URL
    std::stringstream cmd;
    cmd << "\"" << path << "\" --no-playlist -f \"bestvideo+bestaudio/best\" --merge-output-format mp4 --newline ";
    cmd << "-o \"" << outputDir_ << "/%(title)s.%(ext)s\" \"" << url_ << "\" 2>&1";

    std::cout << "[YtDlp] Executing: " << cmd.str() << std::endl;
    
    process_ = _popen(cmd.str().c_str(), "r");
    if (!process_) return;

    char buffer[512];
    while (fgets(buffer, sizeof(buffer), process_) && !cancelled_) {
        std::string line(buffer);
        parseProgressLine(line);
    }
    
    _pclose(process_);
    process_ = nullptr;
}

void YtDlpBridge::cancel() {
    cancelled_ = true;
    // Note: Actually killing a popen process on Windows is tricky.
    // In a real app we'd use QProcess or CreateProcess for better control.
}

void YtDlpBridge::parseProgressLine(const std::string& line) {
    // Look for: [download]  12.3% of 100MiB at ...
    std::regex reg(R"(\[download\]\s+([\d\.]+)\%)");
    std::smatch match;
    if (std::regex_search(line, match, reg)) {
        try {
            float p = std::stof(match[1].str());
            if (progressCb_) {
                DownloadProgress dp;
                dp.id = id_;
                dp.percent = (int)p;
                dp.status = DownloadStatus::Downloading;
                progressCb_(dp);
            }
        } catch (...) {}
    }
}

bool YtDlpBridge::isAvailable() {
    return !ytDlpPath().empty();
}

std::string YtDlpBridge::ytDlpPath() {
    QString appPath = QCoreApplication::applicationDirPath();
    
    // 1. Same folder as exe
    QString path1 = appPath + "/yt-dlp.exe";
    if (QFileInfo::exists(path1)) {
        std::cout << "[YtDlp] Found in app dir: " << path1.toStdString() << std::endl;
        return path1.toStdString();
    }
    
    // 2. ./downloads/yt-dlp.exe relative to app dir
    QString path2 = appPath + "/downloads/yt-dlp.exe";
    if (QFileInfo::exists(path2)) {
        std::cout << "[YtDlp] Found in downloads dir: " << path2.toStdString() << std::endl;
        return path2.toStdString();
    }

    // 2b. Relative to CWD (for dev)
    if (QFileInfo::exists("downloads/yt-dlp.exe")) {
         std::cout << "[YtDlp] Found in CWD downloads: downloads/yt-dlp.exe" << std::endl;
         return fs::absolute("downloads/yt-dlp.exe").string();
    }

    // 3. System PATH
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    QString systemPath = env.value("PATH");
    for (const QString& p : systemPath.split(';')) {
        QString exePath = QDir(p).filePath("yt-dlp.exe");
        if (QFileInfo::exists(exePath)) {
            std::cout << "[YtDlp] Found in PATH: " << exePath.toStdString() << std::endl;
            return exePath.toStdString();
        }
    }

    return "";
}
