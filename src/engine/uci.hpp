#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "engine/engine.hpp"

namespace tempo::engine {

struct UciParseResult {
    enum class Kind {
        Ignore,
        IdName,
        IdAuthor,
        Option,
        UciOk,
        ReadyOk,
        Info,
        BestMove,
        ParseError
    };

    Kind kind = Kind::Ignore;
    std::string text;
    EngineOption option;
    SearchInfo info;
    BestMove bestMove;
};

[[nodiscard]] UciParseResult parseUciLine(
    std::string_view line,
    const std::optional<tempo::core::Board>& board = std::nullopt);

class UciEngine final : public ProcessEngineBase {
public:
    explicit UciEngine(EngineDefinition definition);

    void start() override;
    void newGame() override;
    void setOption(std::string name, std::string value) override;
    void setPosition(const tempo::core::Board& board, const std::vector<tempo::core::Move>& history) override;
    void go(const SearchLimits& limits) override;
    void stop() override;

private:
    void waitUntilReady();
    [[nodiscard]] std::string buildPositionCommand(
        const tempo::core::Board& board,
        const std::vector<tempo::core::Move>& history) const;
};

}  // namespace tempo::engine
