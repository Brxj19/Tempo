#include "engine/cecp.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <sstream>
#include <string>

#include "core/notation.hpp"
#include "core/variant.hpp"

namespace tempo::engine {
namespace {

using SteadyClock = std::chrono::steady_clock;

// Engines from before protocol version 2 never answer "protover", so there is no point in waiting longer
constexpr int kOldEngineWaitMs = 2000;
constexpr int kMinutesMs = 60000;
// An engine without an analysis mode gets this time, and "?" when it has to stop
constexpr const char* kLongSearch = "st 3600";
// "st" knows only whole seconds, so a part of a second is ended with "?" a little early
constexpr double kPartOfMoveTime = 0.9;

std::string secondsText(int milliseconds) {
    std::ostringstream stream;
    stream << static_cast<double>(milliseconds) / 1000.0;
    return stream.str();
}

int elapsedMs(SteadyClock::time_point since) {
    return static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(SteadyClock::now() - since).count());
}

}  // namespace

CecpEngine::CecpEngine(EngineDefinition definition) : ProcessEngineBase(std::move(definition)) {}

void CecpEngine::start() {
    try {
        startProcess();
        sendLine("xboard");
        sendLine("protover 2");
        readFeatures();
        // Show the thinking, and don't think while the other side does
        sendLine("post");
        sendLine("easy");
    } catch (const EngineFailure& failure) {
        quit();
        emitError(failure.error());
    }
}

void CecpEngine::readFeatures() {
    const auto started = SteadyClock::now();
    bool asksForTime = false;
    while (true) {
        const int waitMs = (asksForTime ? timeouts().handshakeMs : std::min(timeouts().handshakeMs, kOldEngineWaitMs)) -
            elapsedMs(started);
        const std::optional<std::string> line = waitMs > 0 ? readLineWithin(waitMs) : std::nullopt;
        if (!line.has_value()) {
            if (asksForTime) {
                fail(EngineErrorCode::HandshakeTimeout, "Timed out waiting for CECP feature done=1");
            }
            return;
        }
        const CecpParseResult parsed = parseCecpLine(*line);
        if (parsed.kind == CecpParseResult::Kind::ParseError) {
            fail(EngineErrorCode::ParseError, parsed.message);
        }
        if (parsed.kind != CecpParseResult::Kind::Feature) {
            continue;
        }
        acceptFeatures(parsed.features);
        if (const auto done = parsed.features.find("done"); done != parsed.features.end()) {
            if (done->second == "1") {
                return;
            }
            asksForTime = true;
        }
    }
}

void CecpEngine::acceptFeatures(const std::map<std::string, std::string>& features) {
    for (const auto& [name, value] : features) {
        const bool on = value != "0";
        if (name == "done") {
            continue;
        }
        if (name == "san" && on) {
            // Moves are sent as e2e4
            sendLine("rejected san");
            continue;
        }
        if (name == "myname") {
            setDetectedName(value);
        } else if (name == "usermove") {
            usesUserMove_ = on;
        } else if (name == "setboard") {
            canSetBoard_ = on;
        } else if (name == "ping") {
            canPing_ = on;
        } else if (name == "time") {
            wantsTime_ = on;
        } else if (name == "analyze") {
            canAnalyze_ = on;
        }
        sendLine("accepted " + name);
    }
}

void CecpEngine::newGame() {
    knowsPosition_ = false;
}

void CecpEngine::setOption(std::string name, std::string value) {
    if (value.empty()) {
        sendLine("option " + name);
        return;
    }
    sendLine("option " + name + "=" + value);
}

void CecpEngine::setPosition(const tempo::core::Board& board, const std::vector<tempo::core::Move>& history) {
    storePositionContext(board, history);
    try {
        const std::vector<tempo::core::Move>& moves = board.moveHistory();
        tempo::core::Board position = board;
        while (!position.moveHistory().empty()) {
            position.unmakeMove();
        }

        const std::string startFen = position.toFen();
        const bool goesOn = knowsPosition_ && startFen == startFen_ && moves_.size() <= moves.size() &&
            std::equal(moves_.begin(), moves_.end(), moves.begin());
        if (goesOn) {
            sendLine("force");
        } else {
            sendStartPosition(position);
            moves_.clear();
        }

        for (std::size_t index = 0; index < moves.size(); ++index) {
            if (index >= moves_.size()) {
                sendLine((usesUserMove_ ? "usermove " : "") + moveText(moves[index], position));
            }
            position.makeMove(moves[index]);
        }
        startFen_ = startFen;
        moves_ = moves;
        knowsPosition_ = true;
        waitForPong();
    } catch (const EngineFailure& failure) {
        quit();
        emitError(failure.error());
    }
}

void CecpEngine::sendStartPosition(const tempo::core::Board& board) {
    sendLine("new");
    limitsSent_.clear();
    if (board.isChess960()) {
        sendLine("variant fischerandom");
    }
    sendLine("force");
    if (board.toFen() == tempo::core::standardRules().initialBoard().toFen()) {
        return;
    }
    if (!canSetBoard_) {
        fail(EngineErrorCode::UnsupportedOption, "This engine can only start from the usual position");
    }
    sendLine("setboard " + board.toFen());
}

std::string CecpEngine::moveText(const tempo::core::Move& move, const tempo::core::Board& board) {
    if (board.isChess960() && move.type == tempo::core::MoveType::CastleKingSide) {
        return "O-O";
    }
    if (board.isChess960() && move.type == tempo::core::MoveType::CastleQueenSide) {
        return "O-O-O";
    }
    return tempo::core::moveToUci(move, board);
}

void CecpEngine::waitForPong() {
    if (!canPing_) {
        return;
    }
    sendLine("ping " + std::to_string(++pingNumber_));
    const std::string answer = "pong " + std::to_string(pingNumber_);
    while (true) {
        const std::string line =
            readLineOrThrow(timeouts().readyMs, EngineErrorCode::ReadyTimeout, "Timed out waiting for CECP pong");
        if (line == answer) {
            return;
        }
        if (line.rfind("Illegal move", 0) == 0) {
            fail(EngineErrorCode::ParseError, parseCecpLine(line).message);
        }
    }
}

void CecpEngine::sendLimits(const SearchLimits& limits) {
    std::vector<std::string> lines;
    const bool white = currentBoard().sideToMove() == tempo::core::Color::White;
    const std::optional<int> ownTime = white ? limits.whiteTimeMs : limits.blackTimeMs;
    const std::optional<int> otherTime = white ? limits.blackTimeMs : limits.whiteTimeMs;
    if (limits.depth.has_value()) {
        lines.push_back("sd " + std::to_string(*limits.depth));
    }
    if (limits.moveTimeMs.has_value()) {
        lines.push_back("st " + std::to_string(std::max(1, (*limits.moveTimeMs + 999) / 1000)));
    } else if (limits.infinite) {
        lines.push_back(kLongSearch);
    } else if (ownTime.has_value() && (limitsSent_.empty() || limitsSent_.front().rfind("level", 0) != 0)) {
        // Sent once: from here on the engine counts the moves itself
        const int seconds = std::max(1, *ownTime / 1000);
        const int increment = (white ? limits.whiteIncrementMs : limits.blackIncrementMs).value_or(0);
        std::string base = std::to_string(seconds / 60);
        if (*ownTime % kMinutesMs != 0) {
            base += (seconds % 60 < 10 ? ":0" : ":") + std::to_string(seconds % 60);
        }
        lines.push_back("level " + std::to_string(limits.movesToGo.value_or(0)) + ' ' + base + ' ' + secondsText(increment));
    } else if (ownTime.has_value()) {
        lines = limitsSent_;
    }
    if (lines != limitsSent_) {
        for (const std::string& line : lines) {
            sendLine(line);
        }
        limitsSent_ = lines;
    }

    if (wantsTime_ && ownTime.has_value()) {
        sendLine("time " + std::to_string(*ownTime / 10));
        sendLine("otim " + std::to_string(otherTime.value_or(*ownTime) / 10));
    }
}

void CecpEngine::go(const SearchLimits& limits) {
    try {
        if (limits.infinite && canAnalyze_) {
            analyze(limits);
            return;
        }
        sendLimits(limits);
        sendLine("go");

        const auto started = SteadyClock::now();
        std::optional<SteadyClock::time_point> stopSentAt;
        bool enoughNodes = false;
        const bool endsBetweenSeconds = limits.moveTimeMs.has_value() && *limits.moveTimeMs % 1000 != 0;
        const auto checkStop = [&] {
            if (stopSentAt.has_value()) {
                if (elapsedMs(*stopSentAt) > timeouts().readyMs) {
                    fail(EngineErrorCode::SearchTimeout, "Engine did not answer the stop command");
                }
                return;
            }
            const bool timeIsUp = endsBetweenSeconds &&
                elapsedMs(started) + timeouts().ioPollMs >= static_cast<int>(*limits.moveTimeMs * kPartOfMoveTime);
            if (timeIsUp || enoughNodes || (limits.stopRequested && limits.stopRequested())) {
                stop();
                stopSentAt = SteadyClock::now();
            }
        };

        while (true) {
            checkStop();
            const std::string line = readLineOrThrow(
                timeouts().searchMs, EngineErrorCode::SearchTimeout, "Timed out waiting for CECP move", checkStop);
            const CecpParseResult parsed = parseCecpLine(line, currentBoard());
            if (parsed.kind == CecpParseResult::Kind::Info) {
                enoughNodes = limits.nodes.has_value() && parsed.info.nodes.value_or(0) >= *limits.nodes;
                infoReceived.notify(parsed.info);
            } else if (parsed.kind == CecpParseResult::Kind::Move) {
                // The engine has made this move on its own board too
                moves_.push_back(parsed.bestMove.move);
                updateCurrentBoard(currentBoard().afterMove(parsed.bestMove.move));
                bestMoveReceived.notify(parsed.bestMove);
                return;
            } else if (parsed.kind == CecpParseResult::Kind::Feature) {
                // Of an engine that needed longer to start than an old one may
                acceptFeatures(parsed.features);
            } else if (parsed.kind == CecpParseResult::Kind::Resign) {
                fail(EngineErrorCode::Resigned, "The engine resigns");
            } else if (parsed.kind == CecpParseResult::Kind::ParseError) {
                fail(EngineErrorCode::ParseError, parsed.message);
            }
        }
    } catch (const EngineFailure& failure) {
        quit();
        emitError(failure.error());
    }
}

void CecpEngine::analyze(const SearchLimits& limits) {
    sendLine("analyze");
    while (!limits.stopRequested || !limits.stopRequested()) {
        const std::optional<std::string> line = readLineWithin(timeouts().ioPollMs);
        if (!line.has_value()) {
            continue;
        }
        const CecpParseResult parsed = parseCecpLine(*line, currentBoard());
        if (parsed.kind == CecpParseResult::Kind::Info) {
            infoReceived.notify(parsed.info);
        }
    }
    sendLine("exit");
}

void CecpEngine::stop() {
    // "Move now": the engine ends the search and answers with its move.
    sendLine("?");
}

}  // namespace tempo::engine
