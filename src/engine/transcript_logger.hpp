#pragma once

#include <fstream>
#include <string>

namespace tempo::engine {

class TranscriptLogger {
public:
    explicit TranscriptLogger(const std::string& path);
    ~TranscriptLogger();

    [[nodiscard]] bool isOpen() const;
    [[nodiscard]] const std::string& path() const;
    void logOutgoing(const std::string& line);
    void logIncoming(const std::string& line);
    void logStderr(const std::string& line);

private:
    void logLine(const char* prefix, const std::string& line);

    std::string path_;
    std::ofstream stream_;
};

}  // namespace tempo::engine
