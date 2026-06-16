#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "engine/engine.hpp"

namespace tempo::engine {

struct CecpParseResult {
    enum class Kind {
        Ignore,
        Feature,
        Move,
        Result,
        Info,
        ParseError
    };

    Kind kind = Kind::Ignore;
    std::map<std::string, std::string> features;
    SearchInfo info;
    BestMove bestMove;
    std::string resultToken;
    std::string message;
};

[[nodiscard]] CecpParseResult parseCecpLine(
    std::string_view line,
    const std::optional<tempo::core::Board>& board = std::nullopt);

class CecpEngine final : public ProcessEngineBase {
public:
    explicit CecpEngine(EngineDefinition definition);

    void start() override;
    void newGame() override;
    void setOption(std::string name, std::string value) override;
    void setPosition(const tempo::core::Board& board, const std::vector<tempo::core::Move>& history) override;
    void go(const SearchLimits& limits) override;
    void stop() override;
};

}  // namespace tempo::engine
