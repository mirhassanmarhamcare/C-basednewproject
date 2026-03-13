#pragma once
#include <string>
#include <map>
#include <vector>

// ─── FileInfo ─────────────────────────────────────────────────────────────────

struct FileInfo {
    size_t      fileSize     = 0;
    bool        acceptsRanges = false;
    std::string filename;         // from Content-Disposition or URL
    std::string contentType;
    std::string finalUrl;         // after redirects
};

// ─── HttpUtils ────────────────────────────────────────────────────────────────

class HttpUtils {
public:
    // Perform HEAD request and fill FileInfo
    // returns false on network error
    static bool getFileInfo(const std::string& url, FileInfo& info);

    // Extract filename from URL path component
    // e.g. "https://example.com/files/report.pdf?token=abc" → "report.pdf"
    static std::string filenameFromUrl(const std::string& url);

    // Extract filename from Content-Disposition header
    // e.g. 'attachment; filename="report.pdf"' → "report.pdf"
    static std::string filenameFromContentDisposition(const std::string& header);

    // Sanitize filename for Windows/Linux filesystem
    static std::string sanitizeFilename(const std::string& name);

    // Resolve output path, avoiding overwrites (adds _2, _3 etc.)
    // e.g. if "report.pdf" exists → "report_2.pdf"
    static std::string resolveOutputPath(const std::string& dir, const std::string& name);

    // Format bytes → human string ("4.1 MB", "512 KB")
    static std::string formatBytes(size_t bytes);

    // Format seconds → ETA string ("2:34", "1h 20m")
    static std::string formatETA(int seconds);

    // Format speed → "1.2 MB/s", "450 KB/s"
    static std::string formatSpeed(double bps);

    // URL encoding / decoding
    static std::string urlDecode(const std::string& encoded);

    // Build User-Agent matching IDM
    static std::string getUserAgent();

private:
    HttpUtils() = delete;
};
