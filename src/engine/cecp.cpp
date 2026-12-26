#include "engine/cecp.hpp"

#include <cctype>
#include <chrono>
#include <optional>
#include <sstream>
#include <string>

#include "core/notation.hpp"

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

std::map<std::string, std::string> parseFeatures(std::string_view text, bool* ok) {
    std::map<std::string, std::string> features;
    *ok = true;
    std::size_t index = 0;
    while (index < text.size()) {
        while (index < text.size() && std::isspace(static_cast<unsigned char>(text[index])) != 0) {
            ++index;
        }
        if (index >= text.size()) {
            break;
        }

        const std::size_t keyStart = index;
        while (index < text.size() && text[index] != '=') {
            ++index;
        }
        if (index >= text.size()) {
            *ok = false;
            return {};
        }
        std::string key(text.substr(keyStart, index - keyStart));
        ++index;

        std::string value;
        if (index < text.size() && text[index] == '"') {
            ++index;
            const std::size_t valueStart = index;
            while (index < text.size() && text[index] != '"') {
                ++index;
            }
            if (index >= text.size()) {
                *ok = false;
                return {};
            }
            value = std::string(text.substr(valueStart, index - valueStart));
            ++index;
        } else {
            const std::size_t valueStart = index;
            while (index < text.size() && std::isspace(static_cast<unsigned char>(text[index])) == 0) {
                ++index;
            }
            value = std::string(text.substr(valueStart, index - valueStart));
        }

        features[key] = value;
    }
    return features;
}

}  // namespace

CecpParseResult parseCecpLine(std::string_view line, const std::optional<tempo::core::Board>& board) {
    CecpParseResult result;
    const std::vector<std::string> tokens = splitTokens(line);
    if (tokens.empty()) {
        return result;
    }

    if (tokens[0] == "feature") {
        bool ok = false;
        result.features = parseFeatures(line.substr(8), &ok);
        result.kind = ok ? CecpParseResult::Kind::Feature : CecpParseResult::Kind::ParseError;
        if (!ok) {
            result.message = "Malformed CECP feature line";
        }
        return result;
    }

    if (tokens[0] == "1-0" || tokens[0] == "0-1" || tokens[0] == "1/2-1/2") {
        result.kind = CecpParseResult::Kind::Result;
        result.resultToken = tokens[0];
        result.message = std::string(line);
        return result;
    }

    if ((tokens[0] == "move" && tokens.size() >= 2) || (tokens[0].size() >= 4 && board.has_value())) {
        const std::string moveToken = tokens[0] == "move" ? tokens[1] : tokens[0];
        if (!board.has_value()) {
            result.kind = CecpParseResult::Kind::ParseError;
            result.message = "Missing board context for CECP move";
            return result;
        }
        auto parsedMove = tempo::core::moveFromUci(moveToken, *board);
        if (!parsedMove.hasValue()) {
            result.kind = CecpParseResult::Kind::ParseError;
            result.message = "Malformed CECP move";
            return result;
        }
        result.kind = CecpParseResult::Kind::Move;
        result.bestMove.move = parsedMove.value();
        return result;
    }

    if (tokens.size() >= 4) {
        auto ply = parseInt(tokens[0]);
        auto score = parseInt(tokens[1]);
        auto time = parseUInt64(tokens[2]);
        auto nodes = parseUInt64(tokens[3]);
        if (ply.has_value() && score.has_value() && time.has_value() && nodes.has_value()) {
            result.kind = CecpParseResult::Kind::Info;
            result.info.depth = *ply;
            result.info.score = SearchScore{SearchScoreKind::Centipawns, *score};
            result.info.timeMs = *time;
            result.info.nodes = *nodes;
            return result;
        }
    }

    return result;
}

CecpEngine::CecpEngine(EngineDefinition definition) : ProcessEngineBase(std::move(definition)) {}

void CecpEngine::start() {
    try {
        startProcess();
        sendLine("xboard");
        sendLine("protover 2");

        while (true) {
            const std::string line = readLineOrThrow(timeouts().handshakeMs, EngineErrorCode::HandshakeTimeout, "Timed out waiting for CECP feature done=1");
            const auto parsed = parseCecpLine(line);
            if (parsed.kind == CecpParseResult::Kind::Feature) {
                const auto myName = parsed.features.find("myname");
                if (myName != parsed.features.end()) {
                    setDetectedName(myName->second);
                }

                for (const auto& [name, value] : parsed.features) {
                    if (name != "done") {
                        sendLine("accepted " + name);
                    }
                    if (name == "done" && value == "1") {
                        return;
                    }
                }
            } else if (parsed.kind == CecpParseResult::Kind::ParseError) {
                fail(EngineErrorCode::ParseError, parsed.message);
            }
        }
    } catch (const EngineFailure& failure) {
        quit();
        emitError(failure.error());
    }
}

void CecpEngine::newGame() {
    sendLine("new");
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
    sendLine("force");
    sendLine("setboard " + board.toFen());
}

void CecpEngine::go(const SearchLimits& limits) {
    try {
        if (limits.depth.has_value()) {
            sendLine("sd " + std::to_string(*limits.depth));
        }
        if (limits.moveTimeMs.has_value()) {
            sendLine("st " + std::to_string(*limits.moveTimeMs / 1000));
        }
        sendLine("go");

        std::optional<std::chrono::steady_clock::time_point> stopSentAt;
        const auto checkStop = [&] {
            const auto now = std::chrono::steady_clock::now();
            if (!stopSentAt.has_value()) {
                if (limits.stopRequested && limits.stopRequested()) {
                    stop();
                    stopSentAt = now;
                }
            } else if (now - *stopSentAt > std::chrono::milliseconds(timeouts().readyMs)) {
                fail(EngineErrorCode::SearchTimeout, "Engine did not answer the stop command");
            }
        };

        while (true) {
            checkStop();
            const std::string line = readLineOrThrow(
                timeouts().searchMs, EngineErrorCode::SearchTimeout, "Timed out waiting for CECP move", checkStop);
            const auto parsed = parseCecpLine(line, currentBoard());
            if (parsed.kind == CecpParseResult::Kind::Info) {
                infoReceived.notify(parsed.info);
            } else if (parsed.kind == CecpParseResult::Kind::Move) {
                bestMoveReceived.notify(parsed.bestMove);
                if (currentBoard().isLegal(parsed.bestMove.move)) {
                    updateCurrentBoard(currentBoard().afterMove(parsed.bestMove.move));
                }
                break;
            } else if (parsed.kind == CecpParseResult::Kind::ParseError) {
                fail(EngineErrorCode::ParseError, parsed.message);
            }
        }
    } catch (const EngineFailure& failure) {
        quit();
        emitError(failure.error());
    }
}

void CecpEngine::stop() {
    // "Move now": the engine ends the search and answers with its move.
    sendLine("?");
}

}  // namespace tempo::engine
