#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "core/expected.hpp"

namespace tempo::engine {

struct TimeoutPolicy {
    int startMs = 5000;
    int handshakeMs = 5000;
    int readyMs = 5000;
    int searchMs = 30000;
    int quitMs = 1000;
    int ioPollMs = 50;
};

enum class EngineProtocol {
    Uci,
    Cecp
};

enum class EngineOptionType {
    Spin,
    Check,
    Combo,
    String,
    Button
};

struct EngineOption {
    std::string name;
    EngineOptionType type = EngineOptionType::String;
    std::optional<int> minValue;
    std::optional<int> maxValue;
    std::string defaultValue;
    std::vector<std::string> comboValues;
};

struct EngineDefinition {
    std::string name;
    std::string detectedName;
    std::string detectedAuthor;
    std::string executablePath;
    EngineProtocol protocol = EngineProtocol::Uci;
    std::string workingDirectory;
    std::vector<std::string> arguments;
    std::vector<EngineOption> advertisedOptions;
    std::map<std::string, std::string> storedOptionValues;
    TimeoutPolicy timeoutPolicy;
    bool transcriptEnabled = false;
    std::string transcriptPath;
};

[[nodiscard]] std::string engineProtocolToString(EngineProtocol protocol);
[[nodiscard]] std::optional<EngineProtocol> engineProtocolFromString(std::string_view text);
[[nodiscard]] std::string engineOptionTypeToString(EngineOptionType type);
[[nodiscard]] std::optional<EngineOptionType> engineOptionTypeFromString(std::string_view text);

class EngineRegistry {
public:
    static bool save(const std::vector<EngineDefinition>& engines, const std::string& path, std::string* errorMessage = nullptr);
    static tempo::core::Expected<std::vector<EngineDefinition>, std::string> load(const std::string& path);
};

}  // namespace tempo::engine
