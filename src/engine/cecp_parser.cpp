#include "engine/cecp.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <optional>
#include <sstream>
#include <string>

#include "core/notation.hpp"

namespace tempo::engine {
namespace {

// Scores from here on mean mate: 100003 is a mate in 3
constexpr int kMateScore = 100000;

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

/// "move e2e4", and the older "1. ... e2e4" and "My move is: e2e4".
std::optional<std::string> moveOf(const std::vector<std::string>& tokens) {
    if (tokens[0] == "move" && tokens.size() >= 2U) {
        return tokens[1];
    }
    if (tokens.size() == 3U && tokens[1] == "..." && std::isdigit(static_cast<unsigned char>(tokens[0][0])) != 0) {
        return tokens[2];
    }
    if (tokens.size() >= 4U && tokens[0] == "My" && tokens[1] == "move" && tokens[2].rfind("is", 0) == 0) {
        return tokens.back();
    }
    return std::nullopt;
}

std::optional<tempo::core::Move> readMove(std::string text, const tempo::core::Board& board) {
    if (const auto move = tempo::core::moveFromUci(text, board); move.hasValue()) {
        return move.value();
    }
    if (const auto move = tempo::core::moveFromSan(text, board); move.hasValue()) {
        return move.value();
    }
    // Some engines write the piece of a promotion as a capital letter
    if (text.size() == 5U) {
        text.back() = static_cast<char>(std::tolower(static_cast<unsigned char>(text.back())));
        if (const auto move = tempo::core::moveFromUci(text, board); move.hasValue()) {
            return move.value();
        }
    }
    return std::nullopt;
}

SearchScore scoreOf(int score) {
    if (std::abs(score) < kMateScore) {
        return {SearchScoreKind::Centipawns, score};
    }
    return {SearchScoreKind::Mate, score > 0 ? score - kMateScore : score + kMateScore};
}

/// The moves behind the four numbers. Some engines put more numbers in front, and move numbers between.
std::vector<tempo::core::Move> lineOf(const std::vector<std::string>& tokens, tempo::core::Board board) {
    std::vector<tempo::core::Move> moves;
    for (std::size_t index = 4; index < tokens.size(); ++index) {
        const std::string text = tokens[index].substr(std::min(tokens[index].find_first_not_of("0123456789."), tokens[index].size()));
        if (text.empty()) {
            continue;
        }
        const auto move = readMove(text[0] == '-' ? tokens[index] : text, board);
        if (!move.has_value()) {
            break;
        }
        moves.push_back(*move);
        board.makeMove(*move);
    }
    return moves;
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

    if (tokens[0] == "pong") {
        result.kind = CecpParseResult::Kind::Pong;
        return result;
    }
    if (tokens[0] == "resign") {
        result.kind = CecpParseResult::Kind::Resign;
        return result;
    }
    if (line.rfind("Illegal move", 0) == 0) {
        result.kind = CecpParseResult::Kind::ParseError;
        result.message = "The engine does not accept a move: " + std::string(line);
        return result;
    }

    if (const std::optional<std::string> moveToken = moveOf(tokens)) {
        if (!board.has_value()) {
            result.kind = CecpParseResult::Kind::ParseError;
            result.message = "Missing board context for CECP move";
            return result;
        }
        const auto move = readMove(*moveToken, *board);
        if (!move.has_value()) {
            result.kind = CecpParseResult::Kind::ParseError;
            result.message = "Malformed CECP move: " + *moveToken;
            return result;
        }
        result.kind = CecpParseResult::Kind::Move;
        result.bestMove.move = *move;
        return result;
    }

    if (tokens.size() >= 4) {
        const auto ply = parseInt(tokens[0]);
        const auto score = parseInt(tokens[1]);
        const auto centiseconds = parseUInt64(tokens[2]);
        const auto nodes = parseUInt64(tokens[3]);
        if (ply.has_value() && score.has_value() && centiseconds.has_value() && nodes.has_value()) {
            result.kind = CecpParseResult::Kind::Info;
            result.info.depth = *ply;
            result.info.score = scoreOf(*score);
            result.info.timeMs = *centiseconds * 10U;
            result.info.nodes = *nodes;
            if (board.has_value()) {
                result.info.pv = lineOf(tokens, *board);
            }
            return result;
        }
    }

    return result;
}

}  // namespace tempo::engine
