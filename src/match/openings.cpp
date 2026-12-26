#include "match/openings.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <map>
#include <optional>
#include <random>
#include <sstream>

#include "core/notation.hpp"
#include "core/variant.hpp"
#include "pgn/reader.hpp"

namespace tempo::match {
namespace {

std::string trim(std::string text) {
    auto notSpace = [](unsigned char ch) { return std::isspace(ch) == 0; };
    text.erase(text.begin(), std::find_if(text.begin(), text.end(), notSpace));
    text.erase(std::find_if(text.rbegin(), text.rend(), notSpace).base(), text.end());
    return text;
}

int numberOr(const std::string& text, int fallback) {
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    return error == std::errc() && end == text.data() + text.size() && value >= 0 ? value : fallback;
}

/// Reads "hmvc 3; fmvn 12; id \"Najdorf\";" into names and values.
std::map<std::string, std::string> parseEpdOperations(const std::string& text) {
    std::map<std::string, std::string> operations;
    std::string operation;
    bool quoted = false;
    const auto store = [&] {
        operation = trim(operation);
        const std::size_t space = operation.find(' ');
        if (!operation.empty()) {
            std::string value = space == std::string::npos ? std::string() : trim(operation.substr(space));
            value.erase(std::remove(value.begin(), value.end(), '"'), value.end());
            operations[operation.substr(0, space)] = value;
        }
        operation.clear();
    };
    for (const char ch : text) {
        if (ch == '"') {
            quoted = !quoted;
        }
        if (ch == ';' && !quoted) {
            store();
        } else {
            operation.push_back(ch);
        }
    }
    store();
    return operations;
}

tempo::core::Expected<OpeningPosition, std::string> parseEpdLine(const std::string& line, std::size_t index) {
    std::istringstream stream(line);
    std::string placement;
    std::string side;
    std::string castling;
    std::string enPassant;
    if (!(stream >> placement >> side >> castling >> enPassant)) {
        return std::string("not a position in EPD or FEN");
    }

    std::string rest;
    std::getline(stream, rest);
    int halfmoveClock = 0;
    int fullmoveNumber = 1;
    std::istringstream counters(rest);
    int first = 0;
    int second = 0;
    if (counters >> first >> second) {
        halfmoveClock = first;
        fullmoveNumber = second;
        rest.clear();
        std::getline(counters, rest);
    }
    const std::map<std::string, std::string> operations = parseEpdOperations(rest);
    if (const auto found = operations.find("hmvc"); found != operations.end()) {
        halfmoveClock = numberOr(found->second, halfmoveClock);
    }
    if (const auto found = operations.find("fmvn"); found != operations.end()) {
        fullmoveNumber = numberOr(found->second, fullmoveNumber);
    }

    const auto board = tempo::core::Board::fromFen(
        placement + ' ' + side + ' ' + castling + ' ' + enPassant + ' ' + std::to_string(halfmoveClock) + ' ' +
        std::to_string(fullmoveNumber));
    if (!board.hasValue()) {
        return std::string("not a position in EPD or FEN");
    }

    OpeningPosition position;
    position.board = board.value();
    const auto id = operations.find("id");
    position.source = id != operations.end() && !id->second.empty() ? id->second : "EPD#" + std::to_string(index + 1U);
    return position;
}

tempo::core::Expected<OpeningPosition, std::string> parsePgnGame(
    const tempo::pgn::RawGame& game,
    std::size_t index,
    int maxPlies) {
    if (game.problem.has_value()) {
        return *game.problem;
    }

    OpeningPosition position;
    position.board = tempo::core::standardRules().initialBoard();
    if (const auto fen = tempo::pgn::findTagValue(game.tags, "FEN"); fen.has_value()) {
        const auto board = tempo::core::Board::fromFen(*fen);
        if (!board.hasValue()) {
            return std::string("the start position (FEN) is not valid");
        }
        position.board = board.value();
    }
    position.source = "PGN#" + std::to_string(index + 1U);
    for (const char* name : {"Opening", "Event"}) {
        const std::string value = tempo::pgn::findTagValue(game.tags, name).value_or("");
        if (!value.empty() && value != "?") {
            position.source = value;
            break;
        }
    }

    int variationDepth = 0;
    for (const tempo::pgn::Token& token : game.tokens) {
        if (token.kind == tempo::pgn::TokenKind::LParen) {
            ++variationDepth;
        } else if (token.kind == tempo::pgn::TokenKind::RParen) {
            --variationDepth;
        }
        if (token.kind != tempo::pgn::TokenKind::Move || variationDepth > 0) {
            continue;
        }
        if (maxPlies > 0 && static_cast<int>(position.history.size()) >= maxPlies) {
            break;
        }

        const auto move = tempo::core::moveFromSan(token.text, position.board);
        if (!move.hasValue()) {
            return token.text + " is " + move.error();
        }
        position.history.push_back(move.value());
        position.board.makeMove(move.value());
    }
    return position;
}

/// One place for the checks, so that the message always says which opening it is about.
std::optional<std::string> addOpening(
    std::vector<OpeningPosition>& positions,
    tempo::core::Expected<OpeningPosition, std::string> opening,
    const std::string& place) {
    if (!opening.hasValue()) {
        return place + ": " + opening.error();
    }
    if (opening.value().board.legalMoves().empty()) {
        return place + ": the game is already over there";
    }
    positions.push_back(std::move(opening.value()));
    return std::nullopt;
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

OpeningFormat openingFormatForPath(std::string_view path) {
    std::string extension(path.substr(path.size() - std::min<std::size_t>(path.size(), 4U)));
    std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return extension == ".pgn" ? OpeningFormat::Pgn : OpeningFormat::Epd;
}

tempo::core::Expected<OpeningSuite, std::string> loadOpenings(
    std::string_view text,
    OpeningFormat format,
    int maxPlies) {
    std::vector<OpeningPosition> positions;

    if (format == OpeningFormat::Epd) {
        std::istringstream stream{std::string(text)};
        std::string line;
        std::size_t lineNumber = 0;
        while (std::getline(stream, line)) {
            ++lineNumber;
            line = trim(line);
            if (line.empty() || line.front() == '#') {
                continue;
            }
            if (auto problem = addOpening(
                    positions, parseEpdLine(line, positions.size()), "Openings file, line " + std::to_string(lineNumber))) {
                return *problem;
            }
        }
    } else {
        const std::vector<tempo::pgn::RawGame> games = tempo::pgn::readRawGames(text);
        for (std::size_t index = 0; index < games.size(); ++index) {
            if (auto problem = addOpening(
                    positions,
                    parsePgnGame(games[index], index, maxPlies),
                    "Openings file, game " + std::to_string(index + 1U))) {
                return *problem;
            }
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
