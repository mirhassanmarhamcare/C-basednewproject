#include "DownloadManager.h"
#include "Database.h"
#include "HttpUtils.h"
#include <iostream>
#include <iomanip>
#include <string>
#include <vector>
#include <sstream>
#include <atomic>
#include <mutex>
#include <map>
#include <thread>
#include <chrono>

#ifdef _WIN32
  #include <windows.h>
  #define ENABLE_ANSI() do { \
      HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE); \
      DWORD m; GetConsoleMode(h, &m); \
      SetConsoleMode(h, m | ENABLE_VIRTUAL_TERMINAL_PROCESSING); } while(0)
#else
  #define ENABLE_ANSI() do {} while(0)
#endif

// ─── ANSI colors ─────────────────────────────────────────────────────────────
#define RESET   "\033[0m"
#define BOLD    "\033[1m"
#define DIM     "\033[2m"
#define GREEN   "\033[32m"
#define CYAN    "\033[36m"
#define YELLOW  "\033[33m"
#define RED     "\033[31m"
#define BLUE    "\033[34m"
#define MAGENTA "\033[35m"
#define WHITE   "\033[37m"

// ─── Progress bar renderer ────────────────────────────────────────────────────

static std::string makeProgressBar(int percent, int width = 30) {
    int filled = (percent * width) / 100;
    std::string bar;
    bar += GREEN;
    bar += std::string(filled, '█');
    bar += DIM;
    bar += std::string(width - filled, '░');
    bar += RESET;
    return bar;
}

// ─── Live display state ────────────────────────────────────────────────────────

struct DisplayRow {
    std::string id;
    std::string filename;
    DownloadProgress latest;
    bool active = true;
};

static std::mutex displayMutex;
static std::map<std::string, DisplayRow> displayRows;
static int consoleRowCount = 0;

static void clearLines(int n) {
    for (int i = 0; i < n; ++i)
        std::cout << "\033[A\033[2K";  // up + clear line
}

static void renderDisplay() {
    std::lock_guard<std::mutex> lock(displayMutex);
    if (consoleRowCount > 0) clearLines(consoleRowCount);

    consoleRowCount = 0;
    for (auto& [id, row] : displayRows) {
        const auto& p = row.latest;
        std::string statusColor, statusStr;

        switch (p.status) {
            case DownloadStatus::Downloading:
                statusColor = GREEN;   statusStr = "↓ Downloading"; break;
            case DownloadStatus::Connecting:
                statusColor = CYAN;    statusStr = "⟳ Connecting";  break;
            case DownloadStatus::Merging:
                statusColor = YELLOW;  statusStr = "⚙ Merging";     break;
            case DownloadStatus::Completed:
                statusColor = GREEN;   statusStr = "✓ Complete";     break;
            case DownloadStatus::Failed:
                statusColor = RED;     statusStr = "✗ Failed";       break;
            case DownloadStatus::Paused:
                statusColor = YELLOW;  statusStr = "⏸ Paused";       break;
            case DownloadStatus::Queued:
                statusColor = DIM;     statusStr = "· Queued";       break;
            case DownloadStatus::Cancelled:
                statusColor = RED;     statusStr = "✗ Cancelled";    break;
            default:
                statusColor = DIM;     statusStr = "Unknown";
        }

        // Line 1: filename + status
        std::cout << BOLD << BLUE << "  " << std::left << std::setw(40)
                  << (row.filename.size() > 40
                      ? row.filename.substr(0, 37) + "..." : row.filename)
                  << RESET
                  << "  " << statusColor << std::setw(16) << statusStr << RESET;

        if (p.totalBytes > 0)
            std::cout << "  " << DIM
                      << HttpUtils::formatBytes(p.downloadedBytes) << " / "
                      << HttpUtils::formatBytes(p.totalBytes)
                      << RESET;
        std::cout << "\n";
        ++consoleRowCount;

        // Line 2: progress bar + speed + ETA + connections
        if (p.status == DownloadStatus::Downloading ||
            p.status == DownloadStatus::Paused      ||
            p.status == DownloadStatus::Merging) {
            std::cout << "  " << makeProgressBar(p.percent)
                      << " " << BOLD << std::setw(4) << p.percent << "%" << RESET
                      << "   " << CYAN << std::setw(12)
                               << HttpUtils::formatSpeed(p.speedBps) << RESET
                      << "  ETA: " << YELLOW
                               << std::setw(7) << HttpUtils::formatETA(p.etaSeconds)
                               << RESET
                      << "  " << DIM << p.activeConnections << " conn" << RESET
                      << "\n";
            ++consoleRowCount;
        } else if (p.status == DownloadStatus::Completed) {
            std::cout << "  " << makeProgressBar(100)
                      << " " << BOLD << "100%" << RESET
                      << "   " << GREEN << HttpUtils::formatBytes(p.totalBytes)
                      << RESET << "\n";
            ++consoleRowCount;
        }
    }

    std::cout.flush();
}

// ─── Banner ───────────────────────────────────────────────────────────────────

static void printBanner() {
    std::cout
        << "\n"
        << BOLD << CYAN
        << "  ███╗   ██╗███████╗██╗  ██╗██╗   ██╗███████╗    ██████╗ ███╗   ███╗\n"
        << "  ████╗  ██║██╔════╝╚██╗██╔╝██║   ██║██╔════╝    ██╔══██╗████╗ ████║\n"
        << "  ██╔██╗ ██║█████╗   ╚███╔╝ ██║   ██║███████╗    ██║  ██║██╔████╔██║\n"
        << "  ██║╚██╗██║██╔══╝   ██╔██╗ ██║   ██║╚════██║    ██║  ██║██║╚██╔╝██║\n"
        << "  ██║ ╚████║███████╗██╔╝ ██╗╚██████╔╝███████║    ██████╔╝██║ ╚═╝ ██║\n"
        << "  ╚═╝  ╚═══╝╚══════╝╚═╝  ╚═╝ ╚═════╝ ╚══════╝    ╚═════╝ ╚═╝     ╚═╝\n"
        << RESET
        << DIM << "                        Nexus Download Manager  v0.1  Phase 1\n"
        << RESET << "\n";
}

static void printHelp() {
    std::cout
        << BOLD << "  Commands:\n" << RESET
        << "  " << CYAN << "add <url> [filename] [dir]" << RESET << "   Add a download\n"
        << "  " << CYAN << "pause <id>"                 << RESET << "          Pause download\n"
        << "  " << CYAN << "resume <id>"                << RESET << "         Resume download\n"
        << "  " << CYAN << "cancel <id>"                << RESET << "         Cancel download\n"
        << "  " << CYAN << "list"                       << RESET << "                Show all downloads\n"
        << "  " << CYAN << "clear"                      << RESET << "               Clear terminal\n"
        << "  " << CYAN << "help"                       << RESET << "                Show this help\n"
        << "  " << CYAN << "exit"                       << RESET << "                Quit\n"
        << "\n";
}

// ─── main ─────────────────────────────────────────────────────────────────────

int main(int argc, char* argv[]) {
    ENABLE_ANSI();
    printBanner();

    // Config
    QueueConfig cfg;
    cfg.maxConcurrentDownloads = 3;
    cfg.connectionsPerDownload = 8;
    cfg.defaultDownloadDir     = "./downloads";

    DownloadManager manager(cfg);

    // Global progress callback → update display rows
    manager.setProgressCallback([](const DownloadProgress& p) {
        std::lock_guard<std::mutex> lock(displayMutex);
        auto& row      = displayRows[p.id];
        row.id         = p.id;
        row.latest     = p;
        // filename is stored when task is added
    });

    // Display refresh thread (10Hz)
    std::atomic<bool> running{ true };
    std::thread displayThread([&]() {
        while (running.load()) {
            renderDisplay();
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    });

    printHelp();
    std::cout << BOLD << "  > " << RESET;

    std::string line;
    while (std::getline(std::cin, line)) {
        // Parse command
        std::istringstream iss(line);
        std::string cmd;
        iss >> cmd;

        if (cmd == "exit" || cmd == "quit") {
            std::cout << "\n" << YELLOW << "  Shutting down...\n" << RESET;
            manager.cancelAll();
            break;
        }
        else if (cmd == "add") {
            std::string url, filename, dir;
            iss >> url >> filename >> dir;
            if (url.empty()) {
                std::cout << RED << "  Usage: add <url> [filename] [dir]\n" << RESET;
            } else {
                std::string id = manager.addDownload(url, filename, dir);
                // Pre-populate display row with a placeholder filename
                {
                    std::lock_guard<std::mutex> lock(displayMutex);
                    displayRows[id].id       = id;
                    displayRows[id].filename = filename.empty()
                        ? HttpUtils::filenameFromUrl(url) : filename;
                }
                std::cout << GREEN << "  Added: " << RESET << id << "\n";
            }
        }
        else if (cmd == "pause") {
            std::string id; iss >> id;
            manager.pauseDownload(id)
                ? std::cout << YELLOW << "  Paused: " << id << "\n" << RESET
                : std::cout << RED    << "  Not found: " << id << "\n" << RESET;
        }
        else if (cmd == "resume") {
            std::string id; iss >> id;
            manager.resumeDownload(id)
                ? std::cout << GREEN  << "  Resumed: " << id << "\n" << RESET
                : std::cout << RED    << "  Not found: " << id << "\n" << RESET;
        }
        else if (cmd == "cancel") {
            std::string id; iss >> id;
            manager.cancelDownload(id)
                ? std::cout << YELLOW << "  Cancelled: " << id << "\n" << RESET
                : std::cout << RED    << "  Not found: " << id << "\n" << RESET;
        }
        else if (cmd == "list") {
            auto ids = manager.getAllIds();
            if (ids.empty()) { std::cout << DIM << "  No downloads.\n" << RESET; }
            else {
                for (auto& id : ids) {
                    auto s = DownloadTask::statusToString(manager.getStatus(id));
                    std::cout << "  " << DIM << id << RESET
                              << "  " << s << "\n";
                }
            }
        }
        else if (cmd == "clear") {
            std::cout << "\033[2J\033[H";
            printBanner();
            consoleRowCount = 0;
        }
        else if (cmd == "help" || cmd == "?") {
            printHelp();
        }
        else if (!cmd.empty()) {
            std::cout << RED << "  Unknown command: " << cmd << "\n" << RESET;
        }

        std::cout << BOLD << "  > " << RESET;
    }

    running.store(false);
    if (displayThread.joinable()) displayThread.join();
    std::cout << "\n";
    return 0;
}
