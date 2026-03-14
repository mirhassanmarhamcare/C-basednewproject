#ifndef STREAM_DETECTOR_H
#define STREAM_DETECTOR_H

#include <string>

enum class StreamType { DirectFile, HLS, DASH, YtDlp };

struct StreamInfo {
    StreamType type;
    std::string finalUrl;     // after redirects
    std::string contentType;
    std::string filename;
    size_t fileSize = 0;
    bool acceptsRanges = false;
};

class StreamDetector {
public:
    static StreamInfo detect(const std::string& url);
private:
    static StreamType guessFromContentType(const std::string& ct);
    static StreamType guessFromUrl(const std::string& url);
};

#endif // STREAM_DETECTOR_H
