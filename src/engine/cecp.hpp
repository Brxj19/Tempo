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
        Pong,
        Resign,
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

private:
    void readFeatures();
    void acceptFeatures(const std::map<std::string, std::string>& features);
    void sendStartPosition(const tempo::core::Board& board);
    void sendLimits(const SearchLimits& limits);
    void waitForPong();
    void analyze(const SearchLimits& limits);
    [[nodiscard]] static std::string moveText(const tempo::core::Move& move, const tempo::core::Board& board);

    // What the protocol says about an engine that doesn't mention the feature
    bool usesUserMove_ = false;
    bool canSetBoard_ = false;
    bool canPing_ = false;
    bool wantsTime_ = true;
    bool canAnalyze_ = true;

    // The game as the engine knows it, so that it only has to be told what is new
    bool knowsPosition_ = false;
    std::string startFen_;
    std::vector<tempo::core::Move> moves_;
    std::vector<std::string> limitsSent_;
    int pingNumber_ = 0;
};

}  // namespace tempo::engine
