#include "engine/uci.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <limits>
#include <sstream>
#include <string>

#include "core/notation.hpp"
#include "core/variant.hpp"

namespace tempo::engine {
namespace {

std::vector<std::string> splitTokens(std::string_view line) {
    std::istringstream stream{std::string(line)};
    std::vector<std::string> tokens;
    std::string token;
    while (stream >> token) {
        tokens.push_back(token);
    }
    return tokens;
}

std::optional<int> parseInt(const std::string& text) {
    try {
        return std::stoi(text);
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<std::uint64_t> parseUInt64(const std::string& text) {
    try {
        return static_cast<std::uint64_t>(std::stoull(text));
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<EngineOption> parseOption(const std::vector<std::string>& tokens) {
    if (tokens.size() < 5 || tokens[0] != "option" || tokens[1] != "name") {
        return std::nullopt;
    }

    EngineOption option;
    std::size_t index = 2;
    while (index < tokens.size() && tokens[index] != "type") {
        if (!option.name.empty()) {
            option.name.push_back(' ');
        }
        option.name += tokens[index++];
    }
    if (index >= tokens.size() - 1) {
        return std::nullopt;
    }

    const auto type = engineOptionTypeFromString(tokens[index + 1]);
    if (!type.has_value()) {
        return std::nullopt;
    }
    option.type = *type;
    index += 2;

    while (index < tokens.size()) {
        if (tokens[index] == "default") {
            ++index;
            while (index < tokens.size() &&
                   tokens[index] != "min" &&
                   tokens[index] != "max" &&
                   tokens[index] != "var") {
                if (!option.defaultValue.empty()) {
                    option.defaultValue.push_back(' ');
                }
                option.defaultValue += tokens[index++];
            }
        } else if (tokens[index] == "min" && index + 1 < tokens.size()) {
            option.minValue = parseInt(tokens[index + 1]);
            index += 2;
        } else if (tokens[index] == "max" && index + 1 < tokens.size()) {
            option.maxValue = parseInt(tokens[index + 1]);
            index += 2;
        } else if (tokens[index] == "var" && index + 1 < tokens.size()) {
            option.comboValues.push_back(tokens[index + 1]);
            index += 2;
        } else {
            ++index;
        }
    }

    return option;
}

std::vector<tempo::core::Move> parsePvMoves(
    const std::vector<std::string>& pvTokens,
    const std::optional<tempo::core::Board>& board) {
    std::vector<tempo::core::Move> pv;
    if (!board.has_value()) {
        return pv;
    }

    tempo::core::Board probe = *board;
    for (const std::string& token : pvTokens) {
        auto parsed = tempo::core::moveFromUci(token, probe);
        if (!parsed.hasValue()) {
            throw std::runtime_error("Invalid PV move");
        }
        pv.push_back(parsed.value());
        probe.makeMove(parsed.value());
    }

    return pv;
}

}  // namespace

UciParseResult parseUciLine(std::string_view line, const std::optional<tempo::core::Board>& board) {
    UciParseResult result;
    const std::vector<std::string> tokens = splitTokens(line);
    if (tokens.empty()) {
        return result;
    }

    if (tokens[0] == "id" && tokens.size() >= 3) {
        if (tokens[1] == "name") {
            result.kind = UciParseResult::Kind::IdName;
            result.text = std::string(line.substr(8));
            return result;
        }
        if (tokens[1] == "author") {
            result.kind = UciParseResult::Kind::IdAuthor;
            result.text = std::string(line.substr(10));
            return result;
        }
        return result;
    }

    if (tokens[0] == "option") {
        const auto option = parseOption(tokens);
        if (!option.has_value()) {
            result.kind = UciParseResult::Kind::ParseError;
            result.text = "Malformed UCI option line";
            return result;
        }
        result.kind = UciParseResult::Kind::Option;
        result.option = *option;
        return result;
    }

    if (tokens[0] == "uciok") {
        result.kind = UciParseResult::Kind::UciOk;
        return result;
    }

    if (tokens[0] == "readyok") {
        result.kind = UciParseResult::Kind::ReadyOk;
        return result;
    }

    if (tokens[0] == "bestmove") {
        if (tokens.size() < 2 || !board.has_value()) {
            result.kind = UciParseResult::Kind::ParseError;
            result.text = "Malformed UCI bestmove line";
            return result;
        }
        auto bestMove = tempo::core::moveFromUci(tokens[1], *board);
        if (!bestMove.hasValue()) {
            result.kind = UciParseResult::Kind::ParseError;
            result.text = "Invalid UCI bestmove";
            return result;
        }
        result.kind = UciParseResult::Kind::BestMove;
        result.bestMove.move = bestMove.value();
        if (tokens.size() >= 4 && tokens[2] == "ponder") {
            tempo::core::Board ponderBoard = board->afterMove(bestMove.value());
            auto ponderMove = tempo::core::moveFromUci(tokens[3], ponderBoard);
            if (!ponderMove.hasValue()) {
                result.kind = UciParseResult::Kind::ParseError;
                result.text = "Invalid UCI ponder move";
                return result;
            }
            result.bestMove.ponder = ponderMove.value();
        }
        return result;
    }

        if (tokens[0] == "info") {
            result.kind = UciParseResult::Kind::Info;
            std::size_t index = 1;
            while (index < tokens.size()) {
                const std::string& token = tokens[index];
            if (token == "multipv" && index + 1 < tokens.size()) {
                auto value = parseInt(tokens[index + 1]);
                if (!value.has_value()) {
                    result.kind = UciParseResult::Kind::ParseError;
                    result.text = "Malformed UCI info multipv";
                    return result;
                }
                result.info.multiPv = *value;
                index += 2;
            } else if (token == "depth" && index + 1 < tokens.size()) {
                auto value = parseInt(tokens[index + 1]);
                if (!value.has_value()) {
                    result.kind = UciParseResult::Kind::ParseError;
                    result.text = "Malformed UCI info depth";
                    return result;
                }
                result.info.depth = *value;
                index += 2;
            } else if (token == "seldepth" && index + 1 < tokens.size()) {
                auto value = parseInt(tokens[index + 1]);
                if (!value.has_value()) {
                    result.kind = UciParseResult::Kind::ParseError;
                    result.text = "Malformed UCI info seldepth";
                    return result;
                }
                result.info.seldepth = *value;
                index += 2;
            } else if (token == "score" && index + 2 < tokens.size()) {
                SearchScore score;
                if (tokens[index + 1] == "cp") {
                    auto value = parseInt(tokens[index + 2]);
                    if (!value.has_value()) {
                        result.kind = UciParseResult::Kind::ParseError;
                        result.text = "Malformed UCI cp score";
                        return result;
                    }
                    score.kind = SearchScoreKind::Centipawns;
                    score.value = *value;
                } else if (tokens[index + 1] == "mate") {
                    auto value = parseInt(tokens[index + 2]);
                    if (!value.has_value()) {
                        result.kind = UciParseResult::Kind::ParseError;
                        result.text = "Malformed UCI mate score";
                        return result;
                    }
                    score.kind = SearchScoreKind::Mate;
                    score.value = *value;
                } else {
                    result.kind = UciParseResult::Kind::ParseError;
                    result.text = "Malformed UCI score kind";
                    return result;
                }
                result.info.score = score;
                index += 3;
            } else if (token == "nodes" && index + 1 < tokens.size()) {
                auto value = parseUInt64(tokens[index + 1]);
                if (!value.has_value()) {
                    result.kind = UciParseResult::Kind::ParseError;
                    result.text = "Malformed UCI nodes";
                    return result;
                }
                result.info.nodes = *value;
                index += 2;
            } else if (token == "nps" && index + 1 < tokens.size()) {
                auto value = parseUInt64(tokens[index + 1]);
                if (!value.has_value()) {
                    result.kind = UciParseResult::Kind::ParseError;
                    result.text = "Malformed UCI nps";
                    return result;
                }
                result.info.nps = *value;
                index += 2;
            } else if (token == "time" && index + 1 < tokens.size()) {
                auto value = parseUInt64(tokens[index + 1]);
                if (!value.has_value()) {
                    result.kind = UciParseResult::Kind::ParseError;
                    result.text = "Malformed UCI time";
                    return result;
                }
                result.info.timeMs = *value;
                index += 2;
            } else if (token == "hashfull" && index + 1 < tokens.size()) {
                auto value = parseInt(tokens[index + 1]);
                if (!value.has_value()) {
                    result.kind = UciParseResult::Kind::ParseError;
                    result.text = "Malformed UCI hashfull";
                    return result;
                }
                result.info.hashfull = *value;
                index += 2;
            } else if (token == "pv") {
                try {
                    result.info.pv = parsePvMoves(
                        std::vector<std::string>(tokens.begin() + static_cast<std::ptrdiff_t>(index + 1), tokens.end()),
                        board);
                } catch (...) {
                    result.kind = UciParseResult::Kind::ParseError;
                    result.text = "Malformed UCI PV";
                }
                return result;
            } else {
                ++index;
            }
        }
        return result;
    }

    return result;
}

UciEngine::UciEngine(EngineDefinition definition) : ProcessEngineBase(std::move(definition)) {}

void UciEngine::start() {
    try {
        startProcess();
        sendLine("uci");

        std::vector<EngineOption> options;
        while (true) {
            const std::string line = readLineOrThrow(timeouts().handshakeMs, EngineErrorCode::HandshakeTimeout, "Timed out waiting for uciok");
            const auto parsed = parseUciLine(line);
            if (parsed.kind == UciParseResult::Kind::IdName) {
                setDetectedName(parsed.text);
            } else if (parsed.kind == UciParseResult::Kind::IdAuthor) {
                setDetectedAuthor(parsed.text);
            } else if (parsed.kind == UciParseResult::Kind::Option) {
                options.push_back(parsed.option);
            } else if (parsed.kind == UciParseResult::Kind::UciOk) {
                break;
            } else if (parsed.kind == UciParseResult::Kind::ParseError) {
                fail(EngineErrorCode::ParseError, parsed.text);
            }
        }

        setAdvertisedOptions(std::move(options));
        waitUntilReady();
    } catch (const EngineFailure& failure) {
        quit();
        emitError(failure.error());
    }
}

void UciEngine::newGame() {
    try {
        sendLine("ucinewgame");
        waitUntilReady();
    } catch (const EngineFailure& failure) {
        quit();
        emitError(failure.error());
    }
}

void UciEngine::setOption(std::string name, std::string value) {
    if (value.empty()) {
        sendLine("setoption name " + name);
        return;
    }
    sendLine("setoption name " + name + " value " + value);
}

void UciEngine::setPosition(const tempo::core::Board& board, const std::vector<tempo::core::Move>& history) {
    storePositionContext(board, history);
    sendLine(buildPositionCommand(board, history));
}

void UciEngine::go(const SearchLimits& limits) {
    try {
        std::ostringstream command;
        command << "go";
        if (limits.ponder) {
            command << " ponder";
        }
        if (limits.whiteTimeMs.has_value()) {
            command << " wtime " << *limits.whiteTimeMs;
        }
        if (limits.blackTimeMs.has_value()) {
            command << " btime " << *limits.blackTimeMs;
        }
        if (limits.whiteIncrementMs.has_value()) {
            command << " winc " << *limits.whiteIncrementMs;
        }
        if (limits.blackIncrementMs.has_value()) {
            command << " binc " << *limits.blackIncrementMs;
        }
        if (limits.movesToGo.has_value()) {
            command << " movestogo " << *limits.movesToGo;
        }
        if (limits.moveTimeMs.has_value()) {
            command << " movetime " << *limits.moveTimeMs;
        }
        if (limits.depth.has_value()) {
            command << " depth " << *limits.depth;
        }
        if (limits.nodes.has_value()) {
            command << " nodes " << *limits.nodes;
        }
        if (limits.infinite) {
            command << " infinite";
        }
        sendLine(command.str());

        std::optional<std::chrono::steady_clock::time_point> stopSentAt;
        const auto checkStop = [&] {
            if (!limits.stopRequested) {
                return;
            }
            const auto now = std::chrono::steady_clock::now();
            if (!stopSentAt.has_value()) {
                if (limits.stopRequested()) {
                    stop();
                    stopSentAt = now;
                }
            } else if (now - *stopSentAt > std::chrono::milliseconds(timeouts().readyMs)) {
                fail(EngineErrorCode::SearchTimeout, "Engine did not answer the stop command");
            }
        };
        // an endless search that can be stopped may be silent for as long as it likes
        const bool patient = limits.infinite && limits.stopRequested;
        const int searchMs = patient ? std::numeric_limits<int>::max() : timeouts().searchMs;

        while (true) {
            checkStop();
            const std::string line = readLineOrThrow(searchMs, EngineErrorCode::SearchTimeout, "Timed out waiting for bestmove", checkStop);
            const auto parsed = parseUciLine(line, currentBoard());
            if (parsed.kind == UciParseResult::Kind::Info) {
                infoReceived.notify(parsed.info);
            } else if (parsed.kind == UciParseResult::Kind::BestMove) {
                bestMoveReceived.notify(parsed.bestMove);
                if (currentBoard().isLegal(parsed.bestMove.move)) {
                    updateCurrentBoard(currentBoard().afterMove(parsed.bestMove.move));
                }
                break;
            } else if (parsed.kind == UciParseResult::Kind::ParseError) {
                fail(EngineErrorCode::ParseError, parsed.text);
            }
        }
    } catch (const EngineFailure& failure) {
        quit();
        emitError(failure.error());
    }
}

void UciEngine::stop() {
    sendLine("stop");
}

void UciEngine::waitUntilReady() {
    sendLine("isready");
    while (true) {
        const std::string line = readLineOrThrow(timeouts().readyMs, EngineErrorCode::ReadyTimeout, "Timed out waiting for readyok");
        const auto parsed = parseUciLine(line);
        if (parsed.kind == UciParseResult::Kind::ReadyOk) {
            return;
        }
        if (parsed.kind == UciParseResult::Kind::ParseError) {
            fail(EngineErrorCode::ParseError, parsed.text);
        }
    }
}

std::string UciEngine::buildPositionCommand(const tempo::core::Board& board, const std::vector<tempo::core::Move>& history) const {
    tempo::core::Board probe = tempo::core::standardRules().initialBoard();
    bool canUseStartPos = !board.isChess960();
    for (const tempo::core::Move& move : history) {
        if (!probe.isLegal(move)) {
            canUseStartPos = false;
            break;
        }
        probe.makeMove(move);
    }

    std::ostringstream command;
    if (canUseStartPos && probe.toFen() == board.toFen()) {
        command << "position startpos";
        if (!history.empty()) {
            command << " moves";
            tempo::core::Board replay = tempo::core::standardRules().initialBoard();
            for (const tempo::core::Move& move : history) {
                command << ' ' << tempo::core::moveToUci(move, replay);
                replay.makeMove(move);
            }
        }
        return command.str();
    }

    if (!board.moveHistory().empty()) {
        // With the moves the engine can see repetitions; the position alone would hide them
        tempo::core::Board replay = board;
        while (!replay.moveHistory().empty()) {
            replay.unmakeMove();
        }
        command << "position fen " << replay.toFen() << " moves";
        for (const tempo::core::Move& move : board.moveHistory()) {
            command << ' ' << tempo::core::moveToUci(move, replay);
            replay.makeMove(move);
        }
        return command.str();
    }
    command << "position fen " << board.toFen();
    return command.str();
}

}  // namespace tempo::engine
