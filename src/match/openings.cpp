#include "match/openings.hpp"

#include <algorithm>
#include <cctype>
#include <random>
#include <sstream>

#include "core/notation.hpp"
#include "core/variant.hpp"

namespace tempo::match {
namespace {

std::string trim(std::string text) {
    auto notSpace = [](unsigned char ch) { return std::isspace(ch) == 0; };
    text.erase(text.begin(), std::find_if(text.begin(), text.end(), notSpace));
    text.erase(std::find_if(text.rbegin(), text.rend(), notSpace).base(), text.end());
    return text;
}

std::vector<std::string> tokenizeMovetext(std::string_view movetext) {
    std::vector<std::string> tokens;
    std::string current;
    int commentDepth = 0;
    int variationDepth = 0;

    for (char ch : movetext) {
        if (commentDepth > 0) {
            if (ch == '}') {
                --commentDepth;
            } else if (ch == '{') {
                ++commentDepth;
            }
            continue;
        }

        if (variationDepth > 0) {
            if (ch == '(') {
                ++variationDepth;
            } else if (ch == ')') {
                --variationDepth;
            }
            continue;
        }

        if (ch == '{') {
            commentDepth = 1;
            continue;
        }
        if (ch == '(') {
            variationDepth = 1;
            continue;
        }

        if (std::isspace(static_cast<unsigned char>(ch)) != 0) {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
            continue;
        }

        current.push_back(ch);
    }

    if (!current.empty()) {
        tokens.push_back(current);
    }

    return tokens;
}

bool isResultToken(std::string_view token) {
    return token == "1-0" || token == "0-1" || token == "1/2-1/2" || token == "*";
}

bool isMoveNumberToken(std::string_view token) {
    return token.find('.') != std::string_view::npos;
}

tempo::core::Expected<OpeningPosition, std::string> parseEpdLine(
    const std::string& line,
    std::size_t index) {
    std::string trimmed = trim(line);
    if (trimmed.empty()) {
        return std::string("Empty opening line");
    }

    const std::size_t semicolon = trimmed.find(';');
    if (semicolon != std::string::npos) {
        trimmed = trim(trimmed.substr(0, semicolon));
    }

    std::istringstream stream(trimmed);
    std::vector<std::string> fields;
    std::string field;
    while (stream >> field) {
        fields.push_back(field);
    }

    if (fields.size() == 4) {
        fields.push_back("0");
        fields.push_back("1");
    }

    if (fields.size() != 6) {
        return std::string("Invalid EPD/FEN opening line");
    }

    std::ostringstream fen;
    for (std::size_t fieldIndex = 0; fieldIndex < fields.size(); ++fieldIndex) {
        if (fieldIndex > 0) {
            fen << ' ';
        }
        fen << fields[fieldIndex];
    }

    auto board = tempo::core::Board::fromFen(fen.str());
    if (!board.hasValue()) {
        return std::string("Failed to parse EPD/FEN opening line");
    }

    OpeningPosition position;
    position.board = board.value();
    position.source = "EPD#" + std::to_string(index + 1);
    return position;
}

tempo::core::Expected<OpeningPosition, std::string> parsePgnGame(
    const std::string& pgn,
    std::size_t index,
    int maxPlies) {
    tempo::core::Board board = tempo::core::standardRules().initialBoard();
    std::string source = "PGN#" + std::to_string(index + 1);
    std::string movetext;

    std::istringstream stream(pgn);
    std::string line;
    while (std::getline(stream, line)) {
        const std::string trimmed = trim(line);
        if (trimmed.empty()) {
            movetext.push_back(' ');
            continue;
        }

        if (trimmed.front() == '[' && trimmed.back() == ']') {
            const std::size_t space = trimmed.find(' ');
            if (space != std::string::npos) {
                const std::string tagName = trimmed.substr(1, space - 1);
                const std::size_t firstQuote = trimmed.find('"');
                const std::size_t lastQuote = trimmed.rfind('"');
                if (firstQuote != std::string::npos && lastQuote > firstQuote) {
                    const std::string value = trimmed.substr(firstQuote + 1, lastQuote - firstQuote - 1);
                    if (tagName == "FEN") {
                        auto parsed = tempo::core::Board::fromFen(value);
                        if (!parsed.hasValue()) {
                            return std::string("Invalid FEN tag in PGN opening");
                        }
                        board = parsed.value();
                    } else if (tagName == "Opening" || tagName == "Event") {
                        source = value;
                    }
                }
            }
            continue;
        }

        movetext += trimmed;
        movetext.push_back(' ');
    }

    std::vector<tempo::core::Move> history;
    const std::vector<std::string> tokens = tokenizeMovetext(movetext);
    for (const std::string& token : tokens) {
        if (token.empty() || isMoveNumberToken(token) || isResultToken(token)) {
            continue;
        }

        auto parsedMove = tempo::core::moveFromSan(token, board);
        if (!parsedMove.hasValue()) {
            return std::string("Invalid SAN in PGN opening");
        }

        history.push_back(parsedMove.value());
        board.makeMove(parsedMove.value());
        if (maxPlies > 0 && static_cast<int>(history.size()) >= maxPlies) {
            break;
        }
    }

    OpeningPosition position;
    position.board = board;
    position.history = history;
    position.source = source;
    return position;
}

}  // namespace

OpeningSuite::OpeningSuite(std::vector<OpeningPosition> positions)
    : positions_(std::move(positions)) {}

bool OpeningSuite::empty() const {
    return positions_.empty();
}

std::size_t OpeningSuite::size() const {
    return positions_.size();
}

const std::vector<OpeningPosition>& OpeningSuite::positions() const {
    return positions_;
}

tempo::core::Expected<OpeningSuite, std::string> loadOpenings(
    std::string_view text,
    OpeningFormat format,
    int maxPlies) {
    std::vector<OpeningPosition> positions;

    if (format == OpeningFormat::Epd) {
        std::istringstream stream{std::string(text)};
        std::string line;
        std::size_t index = 0;
        while (std::getline(stream, line)) {
            const std::string trimmed = trim(line);
            if (trimmed.empty()) {
                continue;
            }
            auto parsed = parseEpdLine(trimmed, index++);
            if (!parsed.hasValue()) {
                return parsed.error();
            }
            positions.push_back(parsed.value());
        }
    } else {
        std::string currentGame;
        std::istringstream stream{std::string(text)};
        std::string line;
        std::size_t gameIndex = 0;
        while (std::getline(stream, line)) {
            if (line.empty() && !currentGame.empty() && currentGame.find("1-0") != std::string::npos) {
                auto parsed = parsePgnGame(currentGame, gameIndex++, maxPlies);
                if (!parsed.hasValue()) {
                    return parsed.error();
                }
                positions.push_back(parsed.value());
                currentGame.clear();
                continue;
            }

            currentGame += line;
            currentGame.push_back('\n');
        }

        if (!trim(currentGame).empty()) {
            auto parsed = parsePgnGame(currentGame, gameIndex, maxPlies);
            if (!parsed.hasValue()) {
                return parsed.error();
            }
            positions.push_back(parsed.value());
        }
    }

    if (positions.empty()) {
        return std::string("No openings loaded");
    }

    return OpeningSuite(std::move(positions));
}

tempo::core::Expected<OpeningSelection, std::string> selectOpening(
    const OpeningSuite& suite,
    std::size_t gameIndex,
    OpeningOrder order,
    bool reversedPairing,
    std::uint64_t seed) {
    if (suite.empty()) {
        return std::string("Opening suite is empty");
    }

    const std::size_t logicalIndex = reversedPairing ? (gameIndex / 2U) : gameIndex;
    std::size_t selectedIndex = logicalIndex % suite.size();

    if (order == OpeningOrder::SeededRandom) {
        std::vector<std::size_t> indices(suite.size());
        for (std::size_t index = 0; index < suite.size(); ++index) {
            indices[index] = index;
        }

        std::mt19937_64 generator(seed);
        std::shuffle(indices.begin(), indices.end(), generator);
        selectedIndex = indices[logicalIndex % indices.size()];
    }

    OpeningSelection selection;
    selection.position = suite.positions()[selectedIndex];
    selection.reversedPair = reversedPairing && (gameIndex % 2U == 1U);
    return selection;
}

}  // namespace tempo::match
