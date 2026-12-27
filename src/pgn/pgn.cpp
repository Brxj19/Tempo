#include "pgn/pgn.hpp"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>

#include "core/notation.hpp"
#include "core/variant.hpp"
#include "match/clock.hpp"

namespace tempo::pgn {
namespace {

enum class TokenKind : std::uint8_t {
    Symbol,
    Comment,
    Nag,
    LParen,
    RParen,
    Result
};

struct Token {
    TokenKind kind = TokenKind::Symbol;
    std::string text;
    int nag = 0;
};

struct ParseContext {
    const std::vector<Token>& tokens;
    std::size_t index = 0;
    std::size_t gameIndex = 0;
    std::optional<std::string> resultToken;
};

std::string todayDate() {
    const std::time_t now = std::time(nullptr);
    std::tm localTime{};
#if defined(_WIN32)
    localtime_s(&localTime, &now);
#else
    localtime_r(&now, &localTime);
#endif
    std::ostringstream stream;
    stream << std::put_time(&localTime, "%Y.%m.%d");
    return stream.str();
}

std::string playerName(const tempo::match::PlayerSpec& player) {
    if (!player.name.empty()) {
        return player.name;
    }
    if (player.engineDefinition.has_value() && !player.engineDefinition->name.empty()) {
        return player.engineDefinition->name;
    }
    return player.kind == tempo::match::PlayerKind::Human ? "Human" : "None";
}

std::string formatEval(const tempo::engine::SearchScore& score) {
    if (score.kind == tempo::engine::SearchScoreKind::Mate) {
        return "#" + std::to_string(score.value);
    }

    std::ostringstream stream;
    stream << (score.value >= 0 ? "+" : "") << std::fixed << std::setprecision(2)
           << (static_cast<double>(score.value) / 100.0);
    return stream.str();
}

std::string moveComment(const tempo::match::MoveRecord& record, bool includeTime) {
    if (!record.info.has_value()) {
        return {};
    }

    std::ostringstream stream;
    bool hasContent = false;
    if (record.info->score.has_value()) {
        stream << formatEval(*record.info->score);
        hasContent = true;
    }
    if (record.info->depth.has_value()) {
        if (hasContent) {
            stream << '/';
        }
        stream << *record.info->depth;
        hasContent = true;
    }
    if (includeTime && record.elapsedMs.has_value()) {
        if (hasContent) {
            stream << ' ';
        }
        stream << std::fixed << std::setprecision(1)
               << (static_cast<double>(*record.elapsedMs) / 1000.0) << 's';
    }

    return hasContent ? " {" + stream.str() + "}" : std::string();
}

std::string trim(std::string text) {
    auto notSpace = [](unsigned char ch) { return std::isspace(ch) == 0; };
    text.erase(text.begin(), std::find_if(text.begin(), text.end(), notSpace));
    text.erase(std::find_if(text.rbegin(), text.rend(), notSpace).base(), text.end());
    return text;
}

bool isResultToken(std::string_view token) {
    return token == "1-0" || token == "0-1" || token == "1/2-1/2" || token == "*";
}

bool isMoveNumberToken(std::string_view token) {
    if (token.empty() || !std::isdigit(static_cast<unsigned char>(token.front()))) {
        return false;
    }
    const auto firstDot = token.find('.');
    return firstDot != std::string_view::npos;
}

std::string escapeTagValue(std::string_view value) {
    std::string escaped;
    escaped.reserve(value.size());
    for (char ch : value) {
        if (ch == '\\' || ch == '"') {
            escaped.push_back('\\');
        }
        escaped.push_back(ch);
    }
    return escaped;
}

std::vector<std::string> splitGames(std::string_view text) {
    std::vector<std::string> games;
    std::istringstream stream{std::string(text)};
    std::string line;
    std::string current;
    bool seenMovetext = false;

    while (std::getline(stream, line)) {
        const std::string trimmed = trim(line);
        const bool isTagLine =
            trimmed.size() >= 2U && trimmed.front() == '[' && trimmed.back() == ']';
        if (isTagLine && seenMovetext && !current.empty()) {
            games.push_back(current);
            current.clear();
            seenMovetext = false;
        }
        if (!trimmed.empty() && !isTagLine) {
            seenMovetext = true;
        }
        current += line;
        current.push_back('\n');
    }

    if (!trim(current).empty()) {
        games.push_back(current);
    }

    return games;
}

tempo::core::Expected<TagPair, std::string> parseTagLine(std::string_view line) {
    if (line.size() < 5U || line.front() != '[' || line.back() != ']') {
        return std::string("Invalid PGN tag line");
    }

    const std::size_t nameStart = 1U;
    std::size_t nameEnd = nameStart;
    while (nameEnd < line.size() && std::isspace(static_cast<unsigned char>(line[nameEnd])) == 0 &&
           line[nameEnd] != ']') {
        ++nameEnd;
    }
    if (nameEnd == nameStart) {
        return std::string("Missing PGN tag name");
    }

    std::size_t valueStart = line.find('"', nameEnd);
    std::size_t valueEnd = line.rfind('"');
    if (valueStart == std::string_view::npos || valueEnd == std::string_view::npos ||
        valueEnd <= valueStart) {
        return std::string("Missing PGN tag value");
    }

    TagPair tag;
    tag.name = std::string(line.substr(nameStart, nameEnd - nameStart));
    tag.value = std::string(line.substr(valueStart + 1U, valueEnd - valueStart - 1U));
    return tag;
}

std::vector<Token> tokenize(std::string_view text) {
    std::vector<Token> tokens;
    std::size_t index = 0;
    while (index < text.size()) {
        const unsigned char ch = static_cast<unsigned char>(text[index]);
        if (std::isspace(ch) != 0) {
            ++index;
            continue;
        }
        if (text[index] == '{') {
            std::size_t end = index + 1U;
            int depth = 1;
            while (end < text.size() && depth > 0) {
                if (text[end] == '{') {
                    ++depth;
                } else if (text[end] == '}') {
                    --depth;
                }
                ++end;
            }
            const std::size_t contentStart = index + 1U;
            const std::size_t contentSize =
                end > contentStart ? std::max<std::size_t>(0U, end - contentStart - 1U) : 0U;
            tokens.push_back(Token{
                TokenKind::Comment,
                std::string(text.substr(contentStart, contentSize)),
                0});
            index = end;
            continue;
        }
        if (text[index] == ';') {
            std::size_t end = index + 1U;
            while (end < text.size() && text[end] != '\n') {
                ++end;
            }
            tokens.push_back(Token{
                TokenKind::Comment,
                std::string(text.substr(index + 1U, end - index - 1U)),
                0});
            index = end;
            continue;
        }
        if (text[index] == '(') {
            tokens.push_back(Token{TokenKind::LParen, "(", 0});
            ++index;
            continue;
        }
        if (text[index] == ')') {
            tokens.push_back(Token{TokenKind::RParen, ")", 0});
            ++index;
            continue;
        }

        std::size_t end = index;
        while (end < text.size()) {
            const char current = text[end];
            if (std::isspace(static_cast<unsigned char>(current)) != 0 ||
                current == '{' || current == '}' || current == '(' || current == ')' ||
                current == ';') {
                break;
            }
            ++end;
        }

        const std::string symbol(text.substr(index, end - index));
        if (!symbol.empty() && symbol.front() == '$' &&
            symbol.size() > 1U &&
            std::all_of(symbol.begin() + 1, symbol.end(), [](char digit) {
                return std::isdigit(static_cast<unsigned char>(digit)) != 0;
            })) {
            tokens.push_back(Token{TokenKind::Nag, symbol, std::stoi(symbol.substr(1))});
        } else if (isResultToken(symbol)) {
            tokens.push_back(Token{TokenKind::Result, symbol, 0});
        } else {
            tokens.push_back(Token{TokenKind::Symbol, symbol, 0});
        }
        index = end;
    }

    return tokens;
}

tempo::core::Expected<ImportedVariation, PgnError> parseVariation(
    ParseContext& context,
    tempo::core::Board board,
    bool nested) {
    ImportedVariation variation;
    std::vector<tempo::core::Board> boardsBeforeMoves;

    while (context.index < context.tokens.size()) {
        const Token& token = context.tokens[context.index];
        switch (token.kind) {
        case TokenKind::Comment:
            if (variation.moves.empty()) {
                variation.leadingComments.push_back(trim(token.text));
            } else {
                variation.moves.back().comments.push_back(trim(token.text));
            }
            ++context.index;
            break;
        case TokenKind::Nag:
            if (variation.moves.empty()) {
                return PgnError{
                    PgnErrorCode::UnexpectedToken,
                    context.gameIndex,
                    context.index,
                    "NAG encountered before any move"};
            }
            variation.moves.back().nags.push_back(token.nag);
            ++context.index;
            break;
        case TokenKind::LParen:
            if (variation.moves.empty()) {
                return PgnError{
                    PgnErrorCode::UnexpectedToken,
                    context.gameIndex,
                    context.index,
                    "Variation encountered before any move"};
            }
            ++context.index;
            {
                auto child = parseVariation(context, boardsBeforeMoves.back(), true);
                if (!child.hasValue()) {
                    return child.error();
                }
                variation.moves.back().variations.push_back(std::move(child.value()));
            }
            break;
        case TokenKind::RParen:
            if (!nested) {
                return PgnError{
                    PgnErrorCode::UnbalancedVariation,
                    context.gameIndex,
                    context.index,
                    "Unexpected closing parenthesis in mainline"};
            }
            ++context.index;
            return variation;
        case TokenKind::Result:
            if (nested) {
                ++context.index;
                break;
            }
            if (!context.resultToken.has_value()) {
                context.resultToken = token.text;
            }
            ++context.index;
            return variation;
        case TokenKind::Symbol:
            if (isMoveNumberToken(token.text)) {
                ++context.index;
                break;
            }

            {
                auto move = tempo::core::moveFromSan(token.text, board);
                if (!move.hasValue()) {
                    return PgnError{
                        PgnErrorCode::IllegalSan,
                        context.gameIndex,
                        context.index,
                        move.error()};
                }

                ImportedMoveNode node;
                node.move = move.value();
                node.san = tempo::core::moveToSan(move.value(), board);
                boardsBeforeMoves.push_back(board);
                board.makeMove(move.value());
                variation.moves.push_back(std::move(node));
            }
            ++context.index;
            break;
        }
    }

    if (nested) {
        return PgnError{
            PgnErrorCode::UnbalancedVariation,
            context.gameIndex,
            context.index,
            "Missing closing parenthesis for variation"};
    }

    return variation;
}

void appendMoveText(
    const ImportedVariation& variation,
    tempo::core::Board board,
    std::ostringstream& out) {
    bool wroteToken = false;
    auto appendSpace = [&]() {
        if (wroteToken) {
            out << ' ';
        }
        wroteToken = true;
    };

    for (const std::string& comment : variation.leadingComments) {
        appendSpace();
        out << '{' << comment << '}';
    }

    for (const ImportedMoveNode& node : variation.moves) {
        const tempo::core::Board preMove = board;
        if (board.sideToMove() == tempo::core::Color::White) {
            appendSpace();
            out << board.fullmoveNumber() << '.';
        } else if (&node == &variation.moves.front()) {
            appendSpace();
            out << board.fullmoveNumber() << "...";
        }

        appendSpace();
        out << tempo::core::moveToSan(node.move, board);

        for (int nag : node.nags) {
            appendSpace();
            out << '$' << nag;
        }
        for (const std::string& comment : node.comments) {
            appendSpace();
            out << '{' << comment << '}';
        }
        for (const ImportedVariation& child : node.variations) {
            appendSpace();
            out << '(';
            std::ostringstream nested;
            appendMoveText(child, preMove, nested);
            out << nested.str() << ')';
        }

        board.makeMove(node.move);
    }
}

std::optional<std::string> findTagValue(
    const std::vector<TagPair>& tags,
    std::string_view name) {
    for (const TagPair& tag : tags) {
        if (tag.name == name) {
            return tag.value;
        }
    }
    return std::nullopt;
}

ImportedGame importedFromRecord(const GameRecord& game, const WriteOptions& options) {
    ImportedGame imported;
    imported.initialBoard = game.startPosition.board;
    imported.resultToken = tempo::match::resultToPgn(game.result);
    imported.tags = {
        {"Event", options.event},
        {"Site", options.site},
        {"Date", options.dateOverride.value_or(todayDate())},
        {"Round", options.round},
        {"White", playerName(game.white)},
        {"Black", playerName(game.black)},
        {"Result", imported.resultToken},
        {"TimeControl", tempo::match::timeControlToPgn(game.timeControl)}
    };
    if (!game.startPosition.openingSource.empty()) {
        imported.tags.push_back({"OpeningSource", game.startPosition.openingSource});
    }
    if (!game.result.reason.empty()) {
        imported.tags.push_back({"Termination", game.result.reason});
    }
    if (game.startPosition.board.toFen() != tempo::core::standardRules().initialBoard().toFen()) {
        imported.tags.push_back({"SetUp", "1"});
        imported.tags.push_back({"FEN", game.startPosition.board.toFen()});
    }

    for (const tempo::match::MoveRecord& record : game.moves) {
        ImportedMoveNode node;
        node.move = record.move;
        node.san = record.san;
        if (options.includeAnnotations) {
            const std::string annotation = moveComment(record, options.includeTimeAnnotations);
            if (!annotation.empty()) {
                node.comments.push_back(annotation.substr(2U, annotation.size() - 3U));
            }
        }
        imported.mainline.moves.push_back(std::move(node));
    }

    return imported;
}

}  // namespace

std::string write(const tempo::match::Game& game, const WriteOptions& options) {
    return write(
        GameRecord{
            game.whitePlayer(),
            game.blackPlayer(),
            game.timeControl(),
            game.startPosition(),
            game.result(),
            game.moveRecords()},
        options);
}

std::string write(const GameRecord& game, const WriteOptions& options) {
    return write(importedFromRecord(game, options));
}

std::string write(const ImportedGame& game) {
    std::ostringstream pgn;

    bool wroteResultTag = false;
    bool wroteSetUp = false;
    bool wroteFen = false;
    for (const TagPair& tag : game.tags) {
        if (tag.name == "Result") {
            pgn << "[Result \"" << escapeTagValue(game.resultToken) << "\"]\n";
            wroteResultTag = true;
            continue;
        }
        if (tag.name == "SetUp") {
            if (game.initialBoard.toFen() != tempo::core::standardRules().initialBoard().toFen()) {
                pgn << "[SetUp \"1\"]\n";
                wroteSetUp = true;
            }
            continue;
        }
        if (tag.name == "FEN") {
            if (game.initialBoard.toFen() != tempo::core::standardRules().initialBoard().toFen()) {
                pgn << "[FEN \"" << escapeTagValue(game.initialBoard.toFen()) << "\"]\n";
                wroteFen = true;
            }
            continue;
        }
        pgn << '[' << tag.name << " \"" << escapeTagValue(tag.value) << "\"]\n";
    }

    if (!wroteResultTag) {
        pgn << "[Result \"" << escapeTagValue(game.resultToken) << "\"]\n";
    }
    if (game.initialBoard.toFen() != tempo::core::standardRules().initialBoard().toFen()) {
        if (!wroteSetUp) {
            pgn << "[SetUp \"1\"]\n";
        }
        if (!wroteFen) {
            pgn << "[FEN \"" << escapeTagValue(game.initialBoard.toFen()) << "\"]\n";
        }
    }
    pgn << '\n';

    appendMoveText(game.mainline, game.initialBoard, pgn);
    if (!game.mainline.moves.empty() || !game.mainline.leadingComments.empty()) {
        pgn << ' ';
    }
    pgn << game.resultToken << '\n';
    return pgn.str();
}

tempo::core::Expected<std::vector<ImportedGame>, PgnError> parse(std::string_view text) {
    try {
        const std::vector<std::string> rawGames = splitGames(text);
        if (rawGames.empty()) {
            return PgnError{PgnErrorCode::EmptyInput, 0, 0, "PGN input is empty"};
        }

        std::vector<ImportedGame> games;
        games.reserve(rawGames.size());
        for (std::size_t gameIndex = 0; gameIndex < rawGames.size(); ++gameIndex) {
            std::istringstream stream(rawGames[gameIndex]);
            std::string line;
            std::vector<TagPair> tags;
            std::ostringstream movetext;
            while (std::getline(stream, line)) {
                const std::string trimmed = trim(line);
                if (trimmed.empty()) {
                    continue;
                }
                if (trimmed.front() == '[' && trimmed.back() == ']') {
                    auto tag = parseTagLine(trimmed);
                    if (!tag.hasValue()) {
                        return PgnError{
                            PgnErrorCode::InvalidTag,
                            gameIndex,
                            0,
                            tag.error()};
                    }
                    tags.push_back(std::move(tag.value()));
                } else {
                    movetext << trimmed << ' ';
                }
            }

            tempo::core::Board initialBoard = tempo::core::standardRules().initialBoard();
            if (const auto fen = findTagValue(tags, "FEN"); fen.has_value()) {
                auto parsedFen = tempo::core::Board::fromFen(*fen);
                if (!parsedFen.hasValue()) {
                    return PgnError{
                        PgnErrorCode::InvalidFen,
                        gameIndex,
                        0,
                        "Invalid FEN tag in PGN"};
                }
                initialBoard = parsedFen.value();
            }

            const std::vector<Token> tokens = tokenize(movetext.str());
            ParseContext context{tokens, 0U, gameIndex, std::nullopt};
            auto mainline = parseVariation(context, initialBoard, false);
            if (!mainline.hasValue()) {
                return mainline.error();
            }
            if (context.index != tokens.size()) {
                return PgnError{
                    PgnErrorCode::UnexpectedToken,
                    gameIndex,
                    context.index,
                    "Unexpected trailing tokens in PGN"};
            }

            ImportedGame imported;
            imported.tags = std::move(tags);
            imported.initialBoard = initialBoard;
            imported.mainline = std::move(mainline.value());
            imported.resultToken = context.resultToken.value_or(
                findTagValue(imported.tags, "Result").value_or("*"));
            games.push_back(std::move(imported));
        }

        return games;
    } catch (const std::exception& exception) {
        return PgnError{
            PgnErrorCode::UnexpectedToken,
            0,
            0,
            exception.what()};
    }
}

std::string writeEpd(const tempo::core::Board& board) {
    std::ostringstream epd;
    const std::string fen = board.toFen();
    const std::size_t fieldEnd = fen.find_last_of(' ');
    const std::size_t fieldStart = fieldEnd == std::string::npos ? std::string::npos : fen.find_last_of(' ', fieldEnd - 1U);
    if (fieldStart == std::string::npos) {
        return fen;
    }

    epd << fen.substr(0, fieldStart);
    epd << " hmvc " << board.halfmoveClock() << ';';
    epd << " fmvn " << board.fullmoveNumber() << ';';
    return epd.str();
}

bool appendToFile(
    const tempo::match::Game& game,
    const std::string& path,
    const WriteOptions& options,
    std::string* errorMessage) {
    std::ofstream stream(path, std::ios::app);
    if (!stream.is_open()) {
        if (errorMessage != nullptr) {
            *errorMessage = "Failed to open PGN output file";
        }
        return false;
    }

    stream << write(game, options) << '\n';
    if (!stream.good()) {
        if (errorMessage != nullptr) {
            *errorMessage = "Failed to append PGN output";
        }
        return false;
    }

    return true;
}

}  // namespace tempo::pgn
