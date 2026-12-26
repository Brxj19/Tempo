#include "match/game.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

#include "core/variant.hpp"
#include "engine/cecp.hpp"
#include "engine/uci.hpp"

namespace tempo::match {
namespace {

GameResult mapCoreResult(tempo::core::GameResult coreResult) {
    switch (coreResult) {
    case tempo::core::GameResult::WhiteWinsCheckmate:
        return {GameOutcome::WhiteWin, GameTermination::Checkmate, "White wins by checkmate"};
    case tempo::core::GameResult::BlackWinsCheckmate:
        return {GameOutcome::BlackWin, GameTermination::Checkmate, "Black wins by checkmate"};
    case tempo::core::GameResult::DrawStalemate:
        return {GameOutcome::Draw, GameTermination::Stalemate, "Draw by stalemate"};
    case tempo::core::GameResult::DrawInsufficientMaterial:
        return {GameOutcome::Draw, GameTermination::InsufficientMaterial, "Draw by insufficient material"};
    case tempo::core::GameResult::DrawThreefoldRepetition:
    case tempo::core::GameResult::DrawFivefoldRepetition:
        return {GameOutcome::Draw, GameTermination::Repetition, "Draw by repetition"};
    case tempo::core::GameResult::DrawFiftyMoveRule:
        return {GameOutcome::Draw, GameTermination::FiftyMoveRule, "Draw by fifty-move rule"};
    case tempo::core::GameResult::DrawSeventyFiveMoveRule:
        return {GameOutcome::Draw, GameTermination::SeventyFiveMoveRule, "Draw by seventy-five-move rule"};
    case tempo::core::GameResult::Ongoing:
        break;
    }

    return {};
}

}  // namespace

ClockState liveClock(
    const GameSnapshot& snapshot,
    tempo::core::Color side,
    std::chrono::steady_clock::time_point now) {
    ClockState state = side == tempo::core::Color::White ? snapshot.whiteClock : snapshot.blackClock;
    if (snapshot.clockRunningFor == side && state.remainingMs.has_value()) {
        const auto passed = std::chrono::duration_cast<std::chrono::milliseconds>(now - snapshot.takenAt);
        state.remainingMs = std::max(0, *state.remainingMs - static_cast<int>(passed.count()));
    }
    return state;
}

StartPosition StartPosition::standard() {
    StartPosition position;
    position.board = tempo::core::standardRules().initialBoard();
    return position;
}

Game::Game(AdjudicationConfig adjudication)
    : adjudicationConfig_(std::move(adjudication)),
      adjudicator_(adjudicationConfig_) {
    board_ = tempo::core::standardRules().initialBoard();
}

void Game::start(PlayerSpec white, PlayerSpec black, TimeControl tc, StartPosition start) {
    clearRunState();

    white_ = std::move(white);
    black_ = std::move(black);
    timeControl_ = std::move(tc);
    startPosition_ = std::move(start);
    board_ = startPosition_.board;
    clock_.emplace(timeControl_);
    adjudicator_ = Adjudicator(adjudicationConfig_);
    running_ = true;
    emitSnapshot();

    if (!setupEngines()) {
        teardownEngines();
        running_ = false;
        return;
    }

    // The start of the engines is not on anybody's clock.
    clockStarted_ = true;
    turnStartTime_ = std::chrono::steady_clock::now();
    emitSnapshot();

    if (white_.kind == PlayerKind::Engine && black_.kind == PlayerKind::Engine) {
        while (running_ && result_.outcome == GameOutcome::Ongoing) {
            if (!processTurn()) {
                break;
            }
        }

        if (running_) {
            teardownEngines();
            running_ = false;
        }
    }
}

void Game::submitHumanMove(tempo::core::Move move) {
    if (!running_) {
        return;
    }

    const tempo::core::Color activeSide = board_.sideToMove();
    if (playerFor(activeSide).kind != PlayerKind::Human) {
        emitGameError(GameError{
            GameErrorCode::UnsupportedPlayer,
            activeSide,
            "It is not a human-controlled turn",
            std::nullopt});
        return;
    }

    const int elapsedMs = elapsedTurnMs();
    if (clock_.has_value() && clock_->wouldFlag(activeSide, elapsedMs)) {
        finishOnTime(activeSide);
        return;
    }

    if (!board_.isLegal(move)) {
        emitGameError(GameError{
            GameErrorCode::IllegalMove,
            activeSide,
            "Illegal human move",
            std::nullopt});
        return;
    }

    applyMove(activeSide, move, std::nullopt, elapsedMs);
}

void Game::resign(tempo::core::Color side) {
    if (!running_) {
        return;
    }

    if (side == tempo::core::Color::White) {
        finalize({GameOutcome::BlackWin, GameTermination::Resignation, "White resigns"});
    } else {
        finalize({GameOutcome::WhiteWin, GameTermination::Resignation, "Black resigns"});
    }
}

void Game::stop() {
    if (!running_) {
        return;
    }
    finalize({GameOutcome::Draw, GameTermination::Stopped, "Game stopped"});
}

void Game::tick() {
    if (!running_ || !clock_.has_value()) {
        return;
    }

    const tempo::core::Color activeSide = board_.sideToMove();
    if (clock_->wouldFlag(activeSide, elapsedTurnMs())) {
        finishOnTime(activeSide);
    }
}

bool Game::canTakeBack() const {
    const std::size_t plies =
        white_.kind == PlayerKind::Human && black_.kind == PlayerKind::Human ? 1U : 2U;
    return result_.outcome == GameOutcome::Ongoing && isHumanTurn() && moves_.size() >= plies;
}

bool Game::takeBack() {
    if (!canTakeBack()) {
        return false;
    }

    const std::size_t plies =
        white_.kind == PlayerKind::Human && black_.kind == PlayerKind::Human ? 1U : 2U;
    const std::size_t kept = moves_.size() - plies;
    moves_.erase(moves_.begin() + static_cast<std::ptrdiff_t>(kept), moves_.end());
    clock_ = clocksBeforeMoves_[kept];
    clocksBeforeMoves_.erase(
        clocksBeforeMoves_.begin() + static_cast<std::ptrdiff_t>(kept), clocksBeforeMoves_.end());
    board_ = startPosition_.board;
    for (const MoveRecord& record : moves_) {
        board_.makeMove(record.move);
    }
    adjudicator_ = Adjudicator(adjudicationConfig_);
    turnStartTime_ = std::chrono::steady_clock::now();
    emitSnapshot();
    return true;
}

void Game::setInterruption(std::function<Interruption()> ask) {
    interruption_ = std::move(ask);
}

bool Game::endIfInterrupted() {
    if (!running_) {
        return false;
    }

    switch (interruption_ ? interruption_() : Interruption::None) {
    case Interruption::None:
        return false;
    case Interruption::Stop:
        stop();
        break;
    case Interruption::WhiteResigns:
        resign(tempo::core::Color::White);
        break;
    case Interruption::BlackResigns:
        resign(tempo::core::Color::Black);
        break;
    }
    return true;
}

const GameResult& Game::result() const {
    return result_;
}

const std::vector<MoveRecord>& Game::moveRecords() const {
    return moves_;
}

const PlayerSpec& Game::whitePlayer() const {
    return white_;
}

const PlayerSpec& Game::blackPlayer() const {
    return black_;
}

const TimeControl& Game::timeControl() const {
    return timeControl_;
}

const StartPosition& Game::startPosition() const {
    return startPosition_;
}

bool Game::isRunning() const {
    return running_;
}

tempo::core::Color Game::sideToMove() const {
    return board_.sideToMove();
}

bool Game::isHumanTurn() const {
    return running_ && playerFor(board_.sideToMove()).kind == PlayerKind::Human;
}

bool Game::isEngineTurn() const {
    return running_ && playerFor(board_.sideToMove()).kind == PlayerKind::Engine;
}

std::vector<tempo::core::Move> Game::legalMoves() const {
    return board_.legalMoves();
}

ClockState Game::displayedClockState(tempo::core::Color side) const {
    return displayedClockStateInternal(side);
}

GameSnapshot Game::snapshot() const {
    GameSnapshot current;
    current.board = board_;
    current.whiteClock = displayedClockStateInternal(tempo::core::Color::White);
    current.blackClock = displayedClockStateInternal(tempo::core::Color::Black);
    current.result = result_;
    current.openingSource = startPosition_.openingSource;
    current.moves = moves_;
    current.takenAt = std::chrono::steady_clock::now();
    if (running_ && clockStarted_ && result_.outcome == GameOutcome::Ongoing) {
        current.clockRunningFor = board_.sideToMove();
    }
    return current;
}

void Game::processEngineTurn() {
    if (!running_ || !isEngineTurn() || result_.outcome != GameOutcome::Ongoing) {
        return;
    }

    processTurn();
}

Game::EngineSlot& Game::slot(tempo::core::Color side) {
    return side == tempo::core::Color::White ? whiteEngine_ : blackEngine_;
}

const Game::EngineSlot& Game::slot(tempo::core::Color side) const {
    return side == tempo::core::Color::White ? whiteEngine_ : blackEngine_;
}

std::vector<tempo::core::Move> Game::currentHistory() const {
    std::vector<tempo::core::Move> history = startPosition_.history;
    history.reserve(history.size() + moves_.size());
    for (const MoveRecord& record : moves_) {
        history.push_back(record.move);
    }
    return history;
}

const PlayerSpec& Game::playerFor(tempo::core::Color side) const {
    return side == tempo::core::Color::White ? white_ : black_;
}

int Game::elapsedTurnMs() const {
    if (!running_ || !clockStarted_) {
        return finalElapsedMs_;
    }

    return static_cast<int>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - turnStartTime_).count());
}

ClockState Game::displayedClockStateInternal(tempo::core::Color side) const {
    if (!clock_.has_value()) {
        return {};
    }

    ClockState state = clock_->state(side);
    if (side != board_.sideToMove() || !state.remainingMs.has_value()) {
        return state;
    }

    const int remaining = std::max(0, *state.remainingMs - elapsedTurnMs());
    state.remainingMs = remaining;
    state.flagFallen = remaining == 0 && clock_->wouldFlag(side, elapsedTurnMs());
    return state;
}

std::optional<int> Game::latestWhiteScoreCp(
    const std::optional<tempo::engine::SearchInfo>& info,
    tempo::core::Color reportingSide) const {
    if (!info.has_value() || !info->score.has_value()) {
        return std::nullopt;
    }

    int value = info->score->value;
    if (info->score->kind == tempo::engine::SearchScoreKind::Mate) {
        value *= 100000;
    }

    return reportingSide == tempo::core::Color::White ? value : -value;
}

std::unique_ptr<tempo::engine::Engine> Game::createEngine(
    const tempo::engine::EngineDefinition& definition) const {
    if (definition.protocol == tempo::engine::EngineProtocol::Cecp) {
        return std::make_unique<tempo::engine::CecpEngine>(definition);
    }
    return std::make_unique<tempo::engine::UciEngine>(definition);
}

bool Game::setupEngines() {
    const bool whiteIsEngine = white_.kind == PlayerKind::Engine;
    const bool blackIsEngine = black_.kind == PlayerKind::Engine;

    if (whiteIsEngine && !white_.engineDefinition.has_value()) {
        emitGameError(GameError{
            GameErrorCode::InvalidConfiguration,
            tempo::core::Color::White,
            "White engine configuration is missing",
            std::nullopt});
        finalize({GameOutcome::Draw, GameTermination::Stopped, "Invalid engine configuration"});
        return false;
    }
    if (blackIsEngine && !black_.engineDefinition.has_value()) {
        emitGameError(GameError{
            GameErrorCode::InvalidConfiguration,
            tempo::core::Color::Black,
            "Black engine configuration is missing",
            std::nullopt});
        finalize({GameOutcome::Draw, GameTermination::Stopped, "Invalid engine configuration"});
        return false;
    }

    if (!whiteIsEngine && !blackIsEngine) {
        return true;
    }

    if (whiteIsEngine) {
        whiteEngine_.engine = createEngine(*white_.engineDefinition);
        if (white_.bookConfig.has_value()) {
            auto book = PolyglotBook::load(white_.bookConfig->path);
            if (!book.hasValue()) {
                emitGameError(GameError{
                    GameErrorCode::InvalidConfiguration,
                    tempo::core::Color::White,
                    book.error(),
                    std::nullopt});
                finalize({GameOutcome::Draw, GameTermination::Stopped, "Invalid book configuration"});
                return false;
            }
            whiteEngine_.book = std::make_unique<PolyglotBook>(std::move(book.value()));
        }
    }
    if (blackIsEngine) {
        blackEngine_.engine = createEngine(*black_.engineDefinition);
        if (black_.bookConfig.has_value()) {
            auto book = PolyglotBook::load(black_.bookConfig->path);
            if (!book.hasValue()) {
                emitGameError(GameError{
                    GameErrorCode::InvalidConfiguration,
                    tempo::core::Color::Black,
                    book.error(),
                    std::nullopt});
                finalize({GameOutcome::Draw, GameTermination::Stopped, "Invalid book configuration"});
                return false;
            }
            blackEngine_.book = std::make_unique<PolyglotBook>(std::move(book.value()));
        }
    }

    auto connectSignals = [this](tempo::core::Color side) {
        EngineSlot& engineSlot = slot(side);
        if (engineSlot.engine == nullptr) {
            return;
        }
        engineSlot.engine->infoReceived.connect([this, side](const tempo::engine::SearchInfo& info) {
            slot(side).latestInfo = info;
            searchInfoUpdated.notify(EngineSearchUpdate{side, board_, info});
        });
        engineSlot.engine->bestMoveReceived.connect([this, side](const tempo::engine::BestMove& bestMove) {
            slot(side).bestMove = bestMove;
        });
        engineSlot.engine->errorOccurred.connect([this, side](const tempo::engine::EngineError& error) {
            slot(side).lastError = error;
        });
        engineSlot.engine->transcriptLineReceived.connect([this, side](const std::string& line) {
            transcriptUpdated.notify(EngineTranscriptUpdate{side, playerFor(side).name, line});
        });
    };

    connectSignals(tempo::core::Color::White);
    connectSignals(tempo::core::Color::Black);

    bool ok = true;
    if (whiteIsEngine) {
        ok = ok && configureEngine(tempo::core::Color::White);
    }
    if (blackIsEngine) {
        ok = ok && configureEngine(tempo::core::Color::Black);
    }
    return ok;
}

bool Game::configureEngine(tempo::core::Color side) {
    EngineSlot& engineSlot = slot(side);
    if (engineSlot.engine == nullptr) {
        return true;
    }
    engineSlot.lastError.reset();
    engineSlot.engine->start();
    if (engineSlot.lastError.has_value()) {
        finishEngineError(side, *engineSlot.lastError);
        return false;
    }

    const tempo::engine::EngineDefinition& definition = *(
        side == tempo::core::Color::White ? white_.engineDefinition : black_.engineDefinition);

    if (definition.protocol == tempo::engine::EngineProtocol::Uci) {
        engineSlot.engine->setOption("UCI_Chess960", board_.isChess960() ? "true" : "false");
    }
    for (const auto& [name, value] : definition.storedOptionValues) {
        engineSlot.engine->setOption(name, value);
    }

    engineSlot.engine->newGame();
    if (engineSlot.lastError.has_value()) {
        finishEngineError(side, *engineSlot.lastError);
        return false;
    }

    return true;
}

bool Game::processTurn() {
    if (endIfInterrupted()) {
        return false;
    }

    const tempo::core::Color activeSide = board_.sideToMove();
    EngineSlot& engineSlot = slot(activeSide);
    engineSlot.bestMove.reset();
    engineSlot.lastError.reset();
    engineSlot.latestInfo.reset();

    const std::vector<tempo::core::Move> history = currentHistory();
    if (engineSlot.book != nullptr) {
        const auto& config = *playerFor(activeSide).bookConfig;
        auto bookMove = engineSlot.book->chooseMove(
            board_,
            config,
            static_cast<int>(history.size()));
        if (!bookMove.hasValue()) {
            emitGameError(GameError{
                GameErrorCode::InvalidConfiguration,
                activeSide,
                bookMove.error(),
                std::nullopt});
            finalize({GameOutcome::Draw, GameTermination::Stopped, "Invalid book configuration"});
            return false;
        }
        if (bookMove.value().has_value()) {
            applyMove(activeSide, *bookMove.value(), std::nullopt, 0);
            return result_.outcome == GameOutcome::Ongoing;
        }
    }

    engineSlot.engine->setPosition(board_, history);
    if (engineSlot.lastError.has_value()) {
        finishEngineError(activeSide, *engineSlot.lastError);
        return false;
    }

    const auto startTime = std::chrono::steady_clock::now();
    turnStartTime_ = startTime;
    tempo::engine::SearchLimits limits = clock_->limitsFor(activeSide);
    if (interruption_) {
        limits.stopRequested = [this] { return interruption_() != Interruption::None; };
    }
    engineSlot.engine->go(limits);
    const int elapsedMs = static_cast<int>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - startTime).count());

    if (endIfInterrupted()) {
        return false;
    }

    if (engineSlot.lastError.has_value()) {
        if (engineSlot.lastError->code == tempo::engine::EngineErrorCode::Resigned) {
            resign(activeSide);
            return false;
        }
        if (engineSlot.lastError->code == tempo::engine::EngineErrorCode::ParseError ||
            engineSlot.lastError->code == tempo::engine::EngineErrorCode::InvalidMove) {
            finishIllegalMoveMessage(activeSide, engineSlot.lastError->message);
            return false;
        }
        finishEngineError(activeSide, *engineSlot.lastError);
        return false;
    }

    if (!engineSlot.bestMove.has_value()) {
        finishEngineError(activeSide, tempo::engine::EngineError{
            tempo::engine::EngineErrorCode::ParseError,
            activeSide == tempo::core::Color::White ? white_.name : black_.name,
            "Engine returned without a move",
            ""});
        return false;
    }

    if (clock_->wouldFlag(activeSide, elapsedMs)) {
        finishOnTime(activeSide);
        return false;
    }

    if (!board_.isLegal(engineSlot.bestMove->move)) {
        finishIllegalMove(activeSide, engineSlot.bestMove->move);
        return false;
    }

    applyMove(activeSide, engineSlot.bestMove->move, engineSlot.latestInfo, elapsedMs);
    return result_.outcome == GameOutcome::Ongoing;
}

bool Game::finishFromCoreResult() {
    const GameResult mapped = mapCoreResult(board_.result());
    if (mapped.outcome == GameOutcome::Ongoing) {
        return false;
    }

    finalize(mapped);
    return true;
}

void Game::emitSnapshot() {
    positionChanged.notify(snapshot());
}

void Game::emitGameError(const GameError& error) {
    errorOccurred.notify(error);
}

void Game::finalize(GameResult result) {
    finalElapsedMs_ = elapsedTurnMs();
    result_ = std::move(result);
    emitSnapshot();
    teardownEngines();
    running_ = false;
    finished.notify(result_);
}

void Game::teardownEngines() {
    if (whiteEngine_.engine != nullptr) {
        whiteEngine_.engine->quit();
    }
    if (blackEngine_.engine != nullptr) {
        blackEngine_.engine->quit();
    }
}

void Game::clearRunState() {
    teardownEngines();
    whiteEngine_ = EngineSlot{};
    blackEngine_ = EngineSlot{};
    moves_.clear();
    clocksBeforeMoves_.clear();
    result_ = {};
    running_ = false;
    clockStarted_ = false;
    finalElapsedMs_ = 0;
    turnStartTime_ = std::chrono::steady_clock::time_point{};
}

void Game::finishIllegalMove(tempo::core::Color offender, const tempo::core::Move& move) {
    finishIllegalMoveMessage(
        offender,
        "Engine produced an illegal move: " + tempo::core::squareToString(move.from) + tempo::core::squareToString(move.to));
}

void Game::finishIllegalMoveMessage(tempo::core::Color offender, const std::string& message) {
    emitGameError(GameError{
        GameErrorCode::IllegalMove,
        offender,
        message,
        std::nullopt});

    if (offender == tempo::core::Color::White) {
        finalize({GameOutcome::BlackWin, GameTermination::IllegalMove, "White loses by illegal move"});
    } else {
        finalize({GameOutcome::WhiteWin, GameTermination::IllegalMove, "Black loses by illegal move"});
    }
}

void Game::finishEngineError(tempo::core::Color offender, const tempo::engine::EngineError& error) {
    emitGameError(GameError{
        GameErrorCode::EngineFailure,
        offender,
        error.message,
        error});

    if (offender == tempo::core::Color::White) {
        finalize({GameOutcome::BlackWin, GameTermination::EngineError, "White loses due to engine error: " + error.message});
    } else {
        finalize({GameOutcome::WhiteWin, GameTermination::EngineError, "Black loses due to engine error: " + error.message});
    }
}

void Game::finishOnTime(tempo::core::Color offender) {
    if (offender == tempo::core::Color::White) {
        finalize({GameOutcome::BlackWin, GameTermination::TimeForfeit, "White loses on time"});
    } else {
        finalize({GameOutcome::WhiteWin, GameTermination::TimeForfeit, "Black loses on time"});
    }
}

void Game::applyMove(
    tempo::core::Color activeSide,
    tempo::core::Move move,
    const std::optional<tempo::engine::SearchInfo>& info,
    std::optional<int> elapsedMs) {
    tempo::core::Board beforeMove = board_;
    MoveRecord record;
    record.side = activeSide;
    record.move = move;
    record.san = tempo::core::moveToSan(move, beforeMove);
    record.info = info;
    record.elapsedMs = elapsedMs;

    clocksBeforeMoves_.push_back(*clock_);
    if (elapsedMs.has_value()) {
        clock_->finishMove(activeSide, *elapsedMs);
    }

    board_.makeMove(move);
    moves_.push_back(record);
    moveMade.notify(record);
    turnStartTime_ = std::chrono::steady_clock::now();
    emitSnapshot();

    if (finishFromCoreResult()) {
        return;
    }

    const int completedFullMoves = static_cast<int>(moves_.size() / 2U);
    if (auto adjudication = adjudicator_.observe(
            completedFullMoves,
            board_,
            latestWhiteScoreCp(info, activeSide));
        adjudication.has_value()) {
        if (adjudication->kind == AdjudicationResultKind::DrawByScore ||
            adjudication->kind == AdjudicationResultKind::DrawByTablebase) {
            finalize({GameOutcome::Draw, GameTermination::AdjudicationDraw, adjudication->reason});
        } else if (adjudication->kind == AdjudicationResultKind::DrawByMaxMoves) {
            finalize({GameOutcome::Draw, GameTermination::MaxMovesDraw, adjudication->reason});
        } else if (adjudication->winner == tempo::core::Color::White) {
            finalize({GameOutcome::WhiteWin, GameTermination::AdjudicationWin, adjudication->reason});
        } else {
            finalize({GameOutcome::BlackWin, GameTermination::AdjudicationWin, adjudication->reason});
        }
    }
}

std::string resultToPgn(const GameResult& result) {
    if (result.termination == GameTermination::Stopped) {
        return "*";
    }

    switch (result.outcome) {
    case GameOutcome::WhiteWin:
        return "1-0";
    case GameOutcome::BlackWin:
        return "0-1";
    case GameOutcome::Draw:
        return "1/2-1/2";
    case GameOutcome::Ongoing:
        break;
    }

    return "*";
}

}  // namespace tempo::match
