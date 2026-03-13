#include "Database.h"
#include <sqlite3.h>
#include <iostream>
#include <sstream>

// ─── Constructor / Destructor ─────────────────────────────────────────────────

Database::Database(const std::string& dbPath) : path_(dbPath) {
    if (sqlite3_open(dbPath.c_str(), &db_) != SQLITE_OK) {
        std::cerr << "[DB] Cannot open: " << sqlite3_errmsg(db_) << "\n";
        db_ = nullptr;
    }
}

Database::~Database() {
    if (db_) sqlite3_close(db_);
}

// ─── Schema init ─────────────────────────────────────────────────────────────

bool Database::init() {
    const std::string sql = 
        "CREATE TABLE IF NOT EXISTS downloads ("
        "  id             TEXT PRIMARY KEY,"
        "  url            TEXT NOT NULL,"
        "  filename       TEXT,"
        "  output_dir     TEXT,"
        "  file_size      INTEGER DEFAULT 0,"
        "  downloaded     INTEGER DEFAULT 0,"
        "  status         INTEGER DEFAULT 0,"
        "  num_chunks     INTEGER DEFAULT 8,"
        "  retry_count    INTEGER DEFAULT 0,"
        "  error_message  TEXT DEFAULT '',"
        "  chunks_json    TEXT DEFAULT '[]',"
        "  created_at     TEXT DEFAULT (datetime('now')),"
        "  completed_at   TEXT DEFAULT ''"
        ");"
        "CREATE INDEX IF NOT EXISTS idx_status ON downloads(status);";
    return exec(sql);
}

// ─── Insert ───────────────────────────────────────────────────────────────────

bool Database::insertDownload(const DownloadRecord& r) {
    const std::string sql =
        "INSERT OR REPLACE INTO downloads "
        "(id, url, filename, output_dir, file_size, downloaded, status, "
        " num_chunks, retry_count, error_message, chunks_json) "
        "VALUES (?,?,?,?,?,?,?,?,?,?,?);";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
        return false;

    sqlite3_bind_text(stmt, 1,  r.id.c_str(),           -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2,  r.url.c_str(),          -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3,  r.filename.c_str(),     -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4,  r.outputDir.c_str(),    -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 5, static_cast<sqlite3_int64>(r.fileSize));
    sqlite3_bind_int64(stmt, 6, static_cast<sqlite3_int64>(r.downloaded));
    sqlite3_bind_int(stmt, 7,   static_cast<int>(r.status));
    sqlite3_bind_int(stmt, 8,   r.numChunks);
    sqlite3_bind_int(stmt, 9,   r.retryCount);
    sqlite3_bind_text(stmt, 10, r.errorMessage.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 11, r.chunksJson.c_str(),   -1, SQLITE_TRANSIENT);

    bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

// ─── Update ───────────────────────────────────────────────────────────────────

bool Database::updateDownload(const DownloadRecord& r) {
    const std::string sql =
        "UPDATE downloads SET "
        "filename=?, file_size=?, downloaded=?, status=?, "
        "retry_count=?, error_message=?, chunks_json=?, completed_at=? "
        "WHERE id=?;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
        return false;

    sqlite3_bind_text(stmt, 1,  r.filename.c_str(),     -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 2, static_cast<sqlite3_int64>(r.fileSize));
    sqlite3_bind_int64(stmt, 3, static_cast<sqlite3_int64>(r.downloaded));
    sqlite3_bind_int(stmt, 4,   static_cast<int>(r.status));
    sqlite3_bind_int(stmt, 5,   r.retryCount);
    sqlite3_bind_text(stmt, 6,  r.errorMessage.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 7,  r.chunksJson.c_str(),   -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 8,  r.completedAt.c_str(),  -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 9,  r.id.c_str(),           -1, SQLITE_TRANSIENT);

    bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

// ─── Delete ───────────────────────────────────────────────────────────────────

bool Database::deleteDownload(const std::string& id) {
    std::string sql = "DELETE FROM downloads WHERE id='" + id + "';";
    return exec(sql);
}

// ─── getAllDownloads ──────────────────────────────────────────────────────────

std::vector<DownloadRecord> Database::getAllDownloads() const {
    std::vector<DownloadRecord> results;
    const std::string sql =
        "SELECT id, url, filename, output_dir, file_size, downloaded, status, "
        "num_chunks, retry_count, error_message, chunks_json, created_at, completed_at "
        "FROM downloads ORDER BY created_at DESC;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
        return results;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        DownloadRecord r;
        auto col = [&](int i) -> std::string {
            const char* s = reinterpret_cast<const char*>(sqlite3_column_text(stmt, i));
            return s ? s : "";
        };
        r.id            = col(0);
        r.url           = col(1);
        r.filename      = col(2);
        r.outputDir     = col(3);
        r.fileSize      = sqlite3_column_int64(stmt, 4);
        r.downloaded    = sqlite3_column_int64(stmt, 5);
        r.status        = static_cast<DownloadStatus>(sqlite3_column_int(stmt, 6));
        r.numChunks     = sqlite3_column_int(stmt, 7);
        r.retryCount    = sqlite3_column_int(stmt, 8);
        r.errorMessage  = col(9);
        r.chunksJson    = col(10);
        r.createdAt     = col(11);
        r.completedAt   = col(12);
        results.push_back(std::move(r));
    }
    sqlite3_finalize(stmt);
    return results;
}

// ─── getDownload ─────────────────────────────────────────────────────────────

DownloadRecord Database::getDownload(const std::string& id) const {
    DownloadRecord r;
    const std::string sql =
        "SELECT id, url, filename, output_dir, file_size, downloaded, status, "
        "num_chunks, retry_count, error_message, chunks_json, created_at, completed_at "
        "FROM downloads WHERE id='" + id + "' LIMIT 1;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
        return r;

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        auto col = [&](int i) -> std::string {
            const char* s = reinterpret_cast<const char*>(sqlite3_column_text(stmt, i));
            return s ? s : "";
        };
        r.id            = col(0);
        r.url           = col(1);
        r.filename      = col(2);
        r.outputDir     = col(3);
        r.fileSize      = sqlite3_column_int64(stmt, 4);
        r.downloaded    = sqlite3_column_int64(stmt, 5);
        r.status        = static_cast<DownloadStatus>(sqlite3_column_int(stmt, 6));
        r.numChunks     = sqlite3_column_int(stmt, 7);
        r.retryCount    = sqlite3_column_int(stmt, 8);
        r.errorMessage  = col(9);
        r.chunksJson    = col(10);
        r.createdAt     = col(11);
        r.completedAt   = col(12);
    }
    sqlite3_finalize(stmt);
    return r;
}

bool Database::exists(const std::string& id) const {
    return !getDownload(id).id.empty();
}

// ─── Chunk persistence (JSON array) ──────────────────────────────────────────
// Simple hand-rolled JSON — avoids pulling in a dependency

bool Database::saveChunks(const std::string& id, const std::vector<Chunk>& chunks) {
    std::ostringstream json;
    json << "[";
    for (size_t i = 0; i < chunks.size(); ++i) {
        const auto& c = chunks[i];
        if (i) json << ",";
        json << "{\"id\":" << c.id
             << ",\"start\":" << c.startByte
             << ",\"end\":"   << c.endByte
             << ",\"dl\":"    << c.downloaded
             << ",\"done\":"  << (c.completed ? 1 : 0)
             << ",\"tmp\":\"" << c.tempFilePath << "\""
             << "}";
    }
    json << "]";

    const std::string sql =
        "UPDATE downloads SET chunks_json=? WHERE id=?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
        return false;

    std::string j = json.str();
    sqlite3_bind_text(stmt, 1, j.c_str(),  -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, id.c_str(), -1, SQLITE_TRANSIENT);
    bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

std::vector<Chunk> Database::loadChunks(const std::string& id) const {
    // Returns the raw JSON — caller can parse with nlohmann/json
    // For now return empty (resume support is Phase 2)
    (void)id;
    return {};
}

// ─── exec helper ─────────────────────────────────────────────────────────────

bool Database::exec(const std::string& sql) const {
    char* err = nullptr;
    int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err);
    if (rc != SQLITE_OK) {
        std::cerr << "[DB] SQL error: " << (err ? err : "unknown") << "\n";
        sqlite3_free(err);
        return false;
    }
    return true;
}
