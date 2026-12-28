#include "pgn/pgn.hpp"

#include <algorithm>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>

#include "core/notation.hpp"
#include "core/variant.hpp"
#include "match/clock.hpp"
#include "pgn/opening_names.hpp"

namespace tempo::pgn {
namespace {

struct ParseContext {
    const std::vector<Token>& tokens;
    std::size_t index = 0;
    std::size_t gameIndex = 0;
    std::optional<std::string> resultToken;
    int depth = 0;
};

constexpr int kMaxVariationDepth = 100;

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

/// "0:04:59.3"
std::string clockTime(int milliseconds) {
    const int tenths = std::max(0, milliseconds) / 100;
    std::ostringstream stream;
    stream << tenths / 36000 << ':' << std::setfill('0') << std::setw(2) << tenths / 600 % 60 << ':'
           << std::setw(2) << tenths / 10 % 60 << '.' << tenths % 10;
    return stream.str();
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

/// A closing brace would end the comment too early.
std::string commentText(std::string comment) {
    std::replace(comment.begin(), comment.end(), '}', ')');
    return comment;
}

std::string moveError(const std::string& move, const tempo::core::Board& board, const std::string& reason) {
    return "Move " + std::to_string(board.fullmoveNumber()) +
        (board.sideToMove() == tempo::core::Color::White ? ". " : "... ") + move + ": " + reason;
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
                variation.leadingComments.push_back(token.text);
            } else {
                variation.moves.back().comments.push_back(token.text);
            }
            ++context.index;
            break;
        case TokenKind::Nag:
            if (!variation.moves.empty()) {
                variation.moves.back().nags.push_back(token.nag);
            }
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
            if (context.depth >= kMaxVariationDepth) {
                return PgnError{
                    PgnErrorCode::UnbalancedVariation,
                    context.gameIndex,
                    context.index,
                    "Too many variations inside each other"};
            }
            ++context.index;
            {
                ++context.depth;
                auto child = parseVariation(context, boardsBeforeMoves.back(), true);
                --context.depth;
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
            if (!context.resultToken.has_value()) {
                context.resultToken = token.text;
            }
            ++context.index;
            return variation;
        case TokenKind::Move:
            {
                auto move = tempo::core::moveFromSan(token.text, board);
                if (!move.hasValue()) {
                    return PgnError{
                        PgnErrorCode::IllegalSan,
                        context.gameIndex,
                        context.index,
                        moveError(token.text, board, move.error())};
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
        out << '{' << commentText(comment) << '}';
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
            out << '{' << commentText(comment) << '}';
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

tempo::core::Expected<ImportedGame, PgnError> importGame(const RawGame& raw, std::size_t gameIndex) {
    if (raw.problem.has_value()) {
        return PgnError{PgnErrorCode::InvalidTag, gameIndex, 0, *raw.problem};
    }

    ImportedGame imported;
    imported.tags = raw.tags;
    imported.initialBoard = tempo::core::standardRules().initialBoard();
    if (const auto fen = findTagValue(raw.tags, "FEN"); fen.has_value()) {
        const auto board = tempo::core::Board::fromFen(*fen);
        if (!board.hasValue()) {
            return PgnError{PgnErrorCode::InvalidFen, gameIndex, 0, "The start position (FEN) is not valid"};
        }
        imported.initialBoard = board.value();
    }

    ParseContext context{raw.tokens, 0U, gameIndex, std::nullopt};
    auto mainline = parseVariation(context, imported.initialBoard, false);
    if (!mainline.hasValue()) {
        return mainline.error();
    }
    imported.mainline = std::move(mainline.value());
    imported.resultToken = context.resultToken.value_or(findTagValue(raw.tags, "Result").value_or("*"));
    return imported;
}

}  // namespace

std::vector<Drawing> drawingsOf(const std::vector<std::string>& comments) {
    std::vector<Drawing> drawings;
    for (const std::string& comment : comments) {
        const std::vector<Drawing> more = drawingsFromComment(comment);
        drawings.insert(drawings.end(), more.begin(), more.end());
    }
    return drawings;
}

void setDrawings(std::vector<std::string>& comments, const std::vector<Drawing>& drawings) {
    if (drawings == drawingsOf(comments)) {
        return;
    }
    for (std::string& comment : comments) {
        comment = commentWithDrawings(comment, {});
    }
    if (comments.empty()) {
        comments.emplace_back();
    }
    comments.front() = commentWithDrawings(comments.front(), drawings);
    comments.erase(std::remove(comments.begin(), comments.end(), std::string()), comments.end());
}

ImportedGame toImportedGame(const GameRecord& game, const WriteOptions& options) {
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
    std::vector<tempo::core::Board> positions{game.startPosition.board};
    for (const tempo::match::MoveRecord& record : game.moves) {
        positions.push_back(positions.back());
        positions.back().makeMove(record.move);
    }
    if (const auto opening = openingNameOf(positions, game.moves.size())) {
        imported.tags.push_back({"ECO", std::string(opening->eco)});
        imported.tags.push_back({"Opening", std::string(opening->name)});
    }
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

    tempo::match::Clock clock(game.timeControl);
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
        if (options.includeClocks && record.elapsedMs.has_value()) {
            clock.finishMove(record.side, *record.elapsedMs);
            const std::optional<int> left = clock.state(record.side).remainingMs;
            node.comments.push_back((left.has_value() ? "[%clk " + clockTime(*left) + "]" : std::string()) +
                "[%emt " + clockTime(*record.elapsedMs) + "]");
        }
        imported.mainline.moves.push_back(std::move(node));
    }
    setDrawings(imported, game.drawings);

    return imported;
}

std::string write(const tempo::match::Game& game, const WriteOptions& options) {
    return write(
        GameRecord{
            game.whitePlayer(),
            game.blackPlayer(),
            game.timeControl(),
            game.startPosition(),
            game.result(),
            game.moveRecords(),
            {}},
        options);
}

std::string write(const GameRecord& game, const WriteOptions& options) {
    return write(toImportedGame(game, options));
}

std::vector<std::vector<Drawing>> drawingsOf(const ImportedGame& game) {
    std::vector<std::vector<Drawing>> drawings{drawingsOf(game.mainline.leadingComments)};
    for (const ImportedMoveNode& node : game.mainline.moves) {
        drawings.push_back(drawingsOf(node.comments));
    }
    return drawings;
}

void setDrawings(ImportedGame& game, const std::vector<std::vector<Drawing>>& drawings) {
    const auto at = [&](std::size_t position) {
        return position < drawings.size() ? drawings[position] : std::vector<Drawing>{};
    };
    setDrawings(game.mainline.leadingComments, at(0));
    for (std::size_t index = 0; index < game.mainline.moves.size(); ++index) {
        setDrawings(game.mainline.moves[index].comments, at(index + 1));
    }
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

PgnFile readFile(std::string_view text) {
    PgnFile file;
    const std::vector<RawGame> rawGames = readRawGames(text);
    file.gameCount = rawGames.size();
    file.games.reserve(rawGames.size());
    for (std::size_t gameIndex = 0; gameIndex < rawGames.size(); ++gameIndex) {
        auto game = importGame(rawGames[gameIndex], gameIndex);
        if (game.hasValue()) {
            file.games.push_back(std::move(game.value()));
        } else {
            file.problems.push_back(game.error());
        }
    }
    if (rawGames.empty()) {
        file.problems.push_back({PgnErrorCode::EmptyInput, 0, 0, "There is no game in this PGN text"});
    }
    return file;
}

tempo::core::Expected<std::vector<ImportedGame>, PgnError> parse(std::string_view text) {
    PgnFile file = readFile(text);
    if (!file.problems.empty()) {
        return file.problems.front();
    }
    return std::move(file.games);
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
