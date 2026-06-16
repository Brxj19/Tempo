#include "engine/transcript_logger.hpp"

namespace tempo::engine {

TranscriptLogger::TranscriptLogger(const std::string& path) : path_(path), stream_(path, std::ios::out | std::ios::trunc) {}

TranscriptLogger::~TranscriptLogger() = default;

bool TranscriptLogger::isOpen() const {
    return stream_.is_open();
}

const std::string& TranscriptLogger::path() const {
    return path_;
}

void TranscriptLogger::logOutgoing(const std::string& line) {
    logLine(">>", line);
}

void TranscriptLogger::logIncoming(const std::string& line) {
    logLine("<<", line);
}

void TranscriptLogger::logStderr(const std::string& line) {
    logLine("!!", line);
}

void TranscriptLogger::logLine(const char* prefix, const std::string& line) {
    if (!stream_.is_open()) {
        return;
    }

    stream_ << prefix << ' ' << line << '\n';
    stream_.flush();
}

}  // namespace tempo::engine
