#include "StreamDetector.h"
#include <curl/curl.h>
#include <iostream>
#include <algorithm>

static size_t header_callback(char* buffer, size_t size, size_t nitems, void* userdata) {
    StreamInfo* info = static_cast<StreamInfo*>(userdata);
    std::string header(buffer, size * nitems);
    
    if (header.find("Content-Type:") == 0 || header.find("content-type:") == 0) {
        info->contentType = header.substr(header.find(':') + 1);
        info->contentType.erase(0, info->contentType.find_first_not_of(" \t\r\n"));
        info->contentType.erase(info->contentType.find_last_not_of(" \t\r\n") + 1);
    } else if (header.find("Content-Length:") == 0 || header.find("content-length:") == 0) {
        try {
            std::string lenStr = header.substr(header.find(':') + 1);
            info->fileSize = std::stoull(lenStr);
        } catch (...) {}
    } else if (header.find("Accept-Ranges: bytes") != std::string::npos || header.find("accept-ranges: bytes") != std::string::npos) {
        info->acceptsRanges = true;
    }
    
    return nitems * size;
}

StreamType StreamDetector::guessFromContentType(const std::string& ct) {
    std::string lct = ct;
    std::transform(lct.begin(), lct.end(), lct.begin(), ::tolower);
    
    if (lct.find("mpegurl") != std::string::npos || lct.find("x-mpegurl") != std::string::npos) {
        return StreamType::HLS;
    }
    if (lct.find("dash+xml") != std::string::npos) {
        return StreamType::DASH;
    }
    return StreamType::DirectFile;
}

StreamType StreamDetector::guessFromUrl(const std::string& url) {
    std::string lurl = url;
    std::transform(lurl.begin(), lurl.end(), lurl.begin(), ::tolower);
    
    if (lurl.find("youtube.com") != std::string::npos || lurl.find("youtu.be") != std::string::npos ||
        lurl.find("tiktok.com") != std::string::npos || lurl.find("instagram.com") != std::string::npos ||
        lurl.find("twitter.com") != std::string::npos || lurl.find("x.com") != std::string::npos ||
        lurl.find("reddit.com") != std::string::npos) {
        return StreamType::YtDlp;
    }
    
    if (lurl.find(".m3u8") != std::string::npos) {
        return StreamType::HLS;
    }
    if (lurl.find(".mpd") != std::string::npos) {
        return StreamType::DASH;
    }
    
    return StreamType::DirectFile;
}

StreamInfo StreamDetector::detect(const std::string& url) {
    StreamInfo info;
    info.finalUrl = url;
    info.type = guessFromUrl(url);
    
    // If it's already flagged for YtDlp, we don't necessarily need the HEAD request
    if (info.type == StreamType::YtDlp) return info;

    CURL* curl = curl_easy_init();
    if (curl) {
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_NOBODY, 1L); // HEAD request
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, header_callback);
        curl_easy_setopt(curl, CURLOPT_HEADERDATA, &info);
        
        char* final_url = nullptr;
        if (curl_easy_perform(curl) == CURLE_OK) {
            curl_easy_getinfo(curl, CURLINFO_EFFECTIVE_URL, &final_url);
            if (final_url) info.finalUrl = final_url;
            
            // Refine guess with content-type
            StreamType ctType = guessFromContentType(info.contentType);
            if (ctType != StreamType::DirectFile) {
                info.type = ctType;
            }
        }
        curl_easy_cleanup(curl);
    }
    
    // If it was DASH, fall back to YtDlp as requested
    if (info.type == StreamType::DASH) info.type = StreamType::YtDlp;

    return info;
}
