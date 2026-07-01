#pragma once

#include <memory>
#include <chrono>
#include <optional>
#include <string>
#include <vector>

#include "core/board.hpp"
#include "core/notation.hpp"
#include "engine/engine.hpp"
#include "engine/option.hpp"
#include "match/adjudication.hpp"
#include "match/book.hpp"
#include "match/clock.hpp"

namespace tempo::match {

enum class PlayerKind {
    Engine,
    Human,
    None
};

struct PlayerSpec {
    PlayerSpec() = default;
    PlayerSpec(
        PlayerKind playerKind,
        std::string playerName,
        std::optional<tempo::engine::EngineDefinition> definition,
        std::optional<BookConfig> book = std::nullopt)
        : kind(playerKind),
          name(std::move(playerName)),
          engineDefinition(std::move(definition)),
          bookConfig(std::move(book)) {}

    PlayerKind kind = PlayerKind::None;
    std::string name;
    std::optional<tempo::engine::EngineDefinition> engineDefinition;
    std::optional<BookConfig> bookConfig;
};

struct StartPosition {
    tempo::core::Board board;
    std::vector<tempo::core::Move> history;
    std::string openingSource;

    static StartPosition standard();
};

enum class GameOutcome {
    Ongoing,
    WhiteWin,
    BlackWin,
    Draw
};

enum class GameTermination {
    Ongoing,
    Checkmate,
    Stalemate,
    InsufficientMaterial,
    Repetition,
    FiftyMoveRule,
    SeventyFiveMoveRule,
    AdjudicationDraw,
    AdjudicationWin,
    MaxMovesDraw,
    TimeForfeit,
    IllegalMove,
    EngineError,
    Resignation,
    Stopped
};

struct GameResult {
    GameOutcome outcome = GameOutcome::Ongoing;
    GameTermination termination = GameTermination::Ongoing;
    std::string reason;
};

enum class GameErrorCode {
    InvalidConfiguration,
    EngineFailure,
    IllegalMove,
    UnsupportedPlayer
};

struct GameError {
    GameErrorCode code = GameErrorCode::InvalidConfiguration;
    std::optional<tempo::core::Color> side;
    std::string message;
    std::optional<tempo::engine::EngineError> engineError;
};

struct MoveRecord {
    tempo::core::Color side = tempo::core::Color::White;
    tempo::core::Move move;
    std::string san;
    std::optional<tempo::engine::SearchInfo> info;
    std::optional<int> elapsedMs;
};

struct EngineSearchUpdate {
    tempo::core::Color side = tempo::core::Color::White;
    tempo::core::Board position;
    tempo::engine::SearchInfo info;
};

struct EngineTranscriptUpdate {
    tempo::core::Color side = tempo::core::Color::White;
    std::string engineName;
    std::string line;
};

struct GameSnapshot {
    tempo::core::Board board;
    ClockState whiteClock;
    ClockState blackClock;
    GameResult result;
    std::string openingSource;
    std::vector<MoveRecord> moves;
};

class Game {
public:
    explicit Game(AdjudicationConfig adjudication = {});

    void start(PlayerSpec white, PlayerSpec black, TimeControl tc, StartPosition start);
    void submitHumanMove(tempo::core::Move move);
    void resign(tempo::core::Color side);
    void stop();
    void tick();

    [[nodiscard]] const GameResult& result() const;
    [[nodiscard]] const std::vector<MoveRecord>& moveRecords() const;
    [[nodiscard]] const PlayerSpec& whitePlayer() const;
    [[nodiscard]] const PlayerSpec& blackPlayer() const;
    [[nodiscard]] const TimeControl& timeControl() const;
    [[nodiscard]] const StartPosition& startPosition() const;
    [[nodiscard]] bool isRunning() const;
    [[nodiscard]] tempo::core::Color sideToMove() const;
    [[nodiscard]] bool isHumanTurn() const;
    [[nodiscard]] bool isEngineTurn() const;
    [[nodiscard]] std::vector<tempo::core::Move> legalMoves() const;
    [[nodiscard]] ClockState displayedClockState(tempo::core::Color side) const;
    [[nodiscard]] GameSnapshot snapshot() const;
    void processEngineTurn();

    tempo::engine::Signal<GameSnapshot> positionChanged;
    tempo::engine::Signal<MoveRecord> moveMade;
    tempo::engine::Signal<GameResult> finished;
    tempo::engine::Signal<GameError> errorOccurred;
    tempo::engine::Signal<EngineSearchUpdate> searchInfoUpdated;
    tempo::engine::Signal<EngineTranscriptUpdate> transcriptUpdated;

private:
    struct EngineSlot {
        std::unique_ptr<tempo::engine::Engine> engine;
        std::unique_ptr<PolyglotBook> book;
        std::optional<tempo::engine::SearchInfo> latestInfo;
        std::optional<tempo::engine::BestMove> bestMove;
        std::optional<tempo::engine::EngineError> lastError;
    };

    [[nodiscard]] EngineSlot& slot(tempo::core::Color side);
    [[nodiscard]] const EngineSlot& slot(tempo::core::Color side) const;
    [[nodiscard]] std::vector<tempo::core::Move> currentHistory() const;
    [[nodiscard]] const PlayerSpec& playerFor(tempo::core::Color side) const;
    [[nodiscard]] int elapsedTurnMs() const;
    [[nodiscard]] ClockState displayedClockStateInternal(tempo::core::Color side) const;
    [[nodiscard]] std::optional<int> latestWhiteScoreCp(
        const std::optional<tempo::engine::SearchInfo>& info,
        tempo::core::Color reportingSide) const;
    [[nodiscard]] std::unique_ptr<tempo::engine::Engine> createEngine(
        const tempo::engine::EngineDefinition& definition) const;

    bool setupEngines();
    bool configureEngine(tempo::core::Color side);
    bool processTurn();
    bool finishFromCoreResult();
    void emitSnapshot();
    void emitGameError(const GameError& error);
    void finalize(GameResult result);
    void teardownEngines();
    void clearRunState();
    void finishIllegalMove(tempo::core::Color offender, const tempo::core::Move& move);
    void finishIllegalMoveMessage(tempo::core::Color offender, const std::string& message);
    void finishEngineError(tempo::core::Color offender, const tempo::engine::EngineError& error);
    void finishOnTime(tempo::core::Color offender);
    void applyMove(
        tempo::core::Color activeSide,
        tempo::core::Move move,
        const std::optional<tempo::engine::SearchInfo>& info,
        std::optional<int> elapsedMs);

    PlayerSpec white_;
    PlayerSpec black_;
    TimeControl timeControl_;
    StartPosition startPosition_;
    tempo::core::Board board_;
    GameResult result_;
    std::vector<MoveRecord> moves_;
    AdjudicationConfig adjudicationConfig_;
    Adjudicator adjudicator_;
    std::optional<Clock> clock_;
    EngineSlot whiteEngine_;
    EngineSlot blackEngine_;
    std::chrono::steady_clock::time_point turnStartTime_{};
    bool running_ = false;
};

[[nodiscard]] std::string resultToPgn(const GameResult& result);

}  // namespace tempo::match
