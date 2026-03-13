#include "HttpUtils.h"
#include <curl/curl.h>
#include <filesystem>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <regex>
#include <iostream>

namespace fs = std::filesystem;

// ─── libcurl header capture callback ────────────────────────────────────────

struct HeaderContext {
    size_t      fileSize     = 0;
    bool        acceptsRanges = false;
    std::string contentDisposition;
    std::string contentType;
    std::string finalUrl;
};

static size_t headerCallback(char* buffer, size_t size, size_t nitems, void* userdata) {
    auto* ctx = static_cast<HeaderContext*>(userdata);
    std::string header(buffer, size * nitems);

    // Normalize to lowercase for comparison
    std::string lower = header;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);

    if (lower.rfind("content-length:", 0) == 0) {
        try { ctx->fileSize = std::stoull(header.substr(16)); } catch(...) {}
    }
    else if (lower.rfind("accept-ranges:", 0) == 0) {
        ctx->acceptsRanges = lower.find("bytes") != std::string::npos;
    }
    else if (lower.rfind("content-disposition:", 0) == 0) {
        ctx->contentDisposition = header.substr(21);
    }
    else if (lower.rfind("content-type:", 0) == 0) {
        ctx->contentType = header.substr(14);
        // trim
        while (!ctx->contentType.empty() &&
               (ctx->contentType.back() == '\r' || ctx->contentType.back() == '\n' ||
                ctx->contentType.back() == ' '))
            ctx->contentType.pop_back();
    }

    return size * nitems;
}

// ─── null write callback (discard body for HEAD-like behavior) ────────────────

static size_t nullWrite(void*, size_t s, size_t n, void*) { return s * n; }

// ─── HttpUtils::getFileInfo ───────────────────────────────────────────────────

bool HttpUtils::getFileInfo(const std::string& url, FileInfo& info) {
    CURL* curl = curl_easy_init();
    if (!curl) return false;

    HeaderContext ctx;

    curl_easy_setopt(curl, CURLOPT_URL,            url.c_str());
    curl_easy_setopt(curl, CURLOPT_NOBODY,         1L);   // HEAD-style
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, headerCallback);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA,     &ctx);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION,  nullWrite);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS,      5L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT,        30L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT,      getUserAgent().c_str());
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_OPTIONS,   CURLSSLOPT_NATIVE_CA);

    // Capture final URL after redirects
    char* effectiveUrl = nullptr;

    CURLcode res = curl_easy_perform(curl);

    if (res != CURLE_OK) {
        std::cerr << "[HttpUtils] HEAD failed: " << curl_easy_strerror(res) << "\n";
        curl_easy_cleanup(curl);
        return false;
    }

    long httpCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
    curl_easy_getinfo(curl, CURLINFO_EFFECTIVE_URL, &effectiveUrl);

    if (effectiveUrl) ctx.finalUrl = effectiveUrl;

    curl_easy_cleanup(curl);

    if (httpCode < 200 || httpCode >= 400) {
        std::cerr << "[HttpUtils] HTTP " << httpCode << " for: " << url << "\n";
        return false;
    }

    info.fileSize      = ctx.fileSize;
    info.acceptsRanges = ctx.acceptsRanges;
    info.contentType   = ctx.contentType;
    info.finalUrl      = ctx.finalUrl.empty() ? url : ctx.finalUrl;

    // Filename: Content-Disposition first, then URL
    if (!ctx.contentDisposition.empty())
        info.filename = filenameFromContentDisposition(ctx.contentDisposition);
    if (info.filename.empty())
        info.filename = filenameFromUrl(info.finalUrl);

    return true;
}

// ─── Filename extraction ──────────────────────────────────────────────────────

std::string HttpUtils::filenameFromUrl(const std::string& url) {
    // Strip query string and fragment
    std::string path = url;
    auto qPos = path.find('?');
    if (qPos != std::string::npos) path = path.substr(0, qPos);
    auto fPos = path.find('#');
    if (fPos != std::string::npos) path = path.substr(0, fPos);

    // Get last path component
    auto slashPos = path.rfind('/');
    if (slashPos != std::string::npos) path = path.substr(slashPos + 1);

    return urlDecode(path);
}

std::string HttpUtils::filenameFromContentDisposition(const std::string& header) {
    std::smatch m;

    // Try filename*= (RFC 5987) first
    std::regex rfc5987("filename\\*\\s*=\\s*[Uu][Tt][Ff]-8''([^\\s;]+)",
                       std::regex::icase);
    if (std::regex_search(header, m, rfc5987))
        return urlDecode(m[1].str());

    // Then filename="..."
    std::regex plain("filename\\s*=\\s*\"([^\"]+)\"",
                     std::regex::icase);
    if (std::regex_search(header, m, plain))
        return m[1].str();

    // Then filename=... (unquoted)
    std::regex unquoted("filename\\s*=\\s*([^\\s;]+)",
                        std::regex::icase);
    if (std::regex_search(header, m, unquoted))
        return m[1].str();

    return "";
}

// ─── sanitizeFilename ────────────────────────────────────────────────────────

std::string HttpUtils::sanitizeFilename(const std::string& name) {
    std::string result;
    result.reserve(name.size());
    for (char c : name) {
        // Windows forbidden chars: \ / : * ? " < > |
        if (c == '\\' || c == '/' || c == ':' || c == '*' ||
            c == '?'  || c == '"' || c == '<' || c == '>' || c == '|')
            result += '_';
        else if (static_cast<unsigned char>(c) < 32)
            continue;  // strip control chars
        else
            result += c;
    }
    // Trim trailing dots/spaces (Windows issue)
    while (!result.empty() && (result.back() == '.' || result.back() == ' '))
        result.pop_back();

    return result.empty() ? "download" : result;
}

// ─── resolveOutputPath ───────────────────────────────────────────────────────

std::string HttpUtils::resolveOutputPath(const std::string& dir, const std::string& name) {
    std::string fullPath = dir + "/" + name;
    if (!fs::exists(fullPath)) return fullPath;

    // Split name into stem + extension
    fs::path p(name);
    std::string stem  = p.stem().string();
    std::string ext   = p.extension().string();

    for (int i = 2; i < 1000; ++i) {
        std::string candidate = dir + "/" + stem + "_" + std::to_string(i) + ext;
        if (!fs::exists(candidate)) return candidate;
    }
    return fullPath + "_copy";
}

// ─── Formatting ──────────────────────────────────────────────────────────────

std::string HttpUtils::formatBytes(size_t bytes) {
    std::ostringstream ss;
    if      (bytes >= 1024ULL*1024*1024) ss << std::fixed << std::setprecision(2) << bytes/1073741824.0 << " GB";
    else if (bytes >= 1024*1024)         ss << std::fixed << std::setprecision(1) << bytes/1048576.0   << " MB";
    else if (bytes >= 1024)              ss << std::fixed << std::setprecision(1) << bytes/1024.0      << " KB";
    else                                 ss << bytes << " B";
    return ss.str();
}

std::string HttpUtils::formatSpeed(double bps) {
    return formatBytes(static_cast<size_t>(bps)) + "/s";
}

std::string HttpUtils::formatETA(int seconds) {
    if (seconds < 0)  return "--:--";
    if (seconds == 0) return "0:00";

    int h = seconds / 3600;
    int m = (seconds % 3600) / 60;
    int s = seconds % 60;

    std::ostringstream ss;
    if (h > 0) ss << h << "h " << m << "m";
    else       ss << m << ":" << std::setw(2) << std::setfill('0') << s;
    return ss.str();
}

// ─── URL decode ──────────────────────────────────────────────────────────────

std::string HttpUtils::urlDecode(const std::string& encoded) {
    CURL* curl = curl_easy_init();
    if (!curl) return encoded;
    int outLen = 0;
    char* decoded = curl_easy_unescape(curl, encoded.c_str(),
                                       static_cast<int>(encoded.size()), &outLen);
    std::string result(decoded, outLen);
    curl_free(decoded);
    curl_easy_cleanup(curl);
    return result;
}

// ─── User-Agent ──────────────────────────────────────────────────────────────

std::string HttpUtils::getUserAgent() {
    // Match IDM's UA for maximum server compatibility
    return "Mozilla/5.0 (Windows NT 10.0; Win64; x64) "
           "AppleWebKit/537.36 (KHTML, like Gecko) "
           "Chrome/120.0.0.0 Safari/537.36";
}
