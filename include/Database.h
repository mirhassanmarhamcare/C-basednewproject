#pragma once
#include "DownloadTask.h"
#include <string>
#include <vector>
#include <memory>

// forward-declare sqlite3 so consumers don't need the header
struct sqlite3;

// ─── Persisted download record ────────────────────────────────────────────────

struct DownloadRecord {
    std::string    id;
    std::string    url;
    std::string    filename;
    std::string    outputDir;
    size_t         fileSize      = 0;
    size_t         downloaded    = 0;
    DownloadStatus status        = DownloadStatus::Queued;
    int            numChunks     = 8;
    int            retryCount    = 0;
    std::string    errorMessage;
    std::string    createdAt;    // ISO-8601
    std::string    completedAt;
    // chunk resume data (JSON blob: [{id,start,end,downloaded,completed}, ...])
    std::string    chunksJson;
};

// ─── Database ─────────────────────────────────────────────────────────────────

class Database {
public:
    explicit Database(const std::string& dbPath);
    ~Database();

    // Schema
    bool init();         // create tables if not exist

    // CRUD
    bool insertDownload(const DownloadRecord& rec);
    bool updateDownload(const DownloadRecord& rec);
    bool deleteDownload(const std::string& id);

    // Query
    std::vector<DownloadRecord>    getAllDownloads()  const;
    DownloadRecord                 getDownload(const std::string& id) const;
    bool                           exists(const std::string& id)      const;

    // Chunk resume helpers
    bool saveChunks(const std::string& id, const std::vector<Chunk>& chunks);
    std::vector<Chunk> loadChunks(const std::string& id) const;

private:
    bool exec(const std::string& sql) const;

    sqlite3*    db_  = nullptr;
    std::string path_;
};
