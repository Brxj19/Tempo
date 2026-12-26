#include "tui/game_record.hpp"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <utility>

#include "core/notation.hpp"
#include "core/variant.hpp"
#include "pgn/pgn.hpp"

namespace tempo::tui {
namespace {

using tempo::core::Board;
using tempo::core::Color;
using tempo::core::GameResult;
using tempo::core::Move;

// "Nxe5+", "Ne5" and "N e5" all name the same move
std::string plainNotation(std::string_view text) {
    std::string plain;
    for (const char symbol : text) {
        if (symbol == '0') {
            plain += 'O';
        } else if (std::isalnum(static_cast<unsigned char>(symbol)) != 0 && symbol != 'x') {
            plain += symbol;
        }
    }
    return plain;
}

std::string lowered(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char symbol) {
        return static_cast<char>(std::tolower(symbol));
    });
    return text;
}

}  // namespace

std::optional<Move> parseTypedMove(const Board& board, std::string_view text) {
    const std::string wanted = plainNotation(text);
    if (wanted.empty()) {
        return std::nullopt;
    }
    std::vector<Move> similar;
    for (const Move& move : board.legalMoves()) {
        const std::string san = plainNotation(tempo::core::moveToSan(move, board));
        const std::string uci = tempo::core::moveToUci(move, board);
        if (san == wanted || uci == wanted) {
            return move;
        }
        if (lowered(san) == lowered(wanted) || uci == lowered(wanted)) {
            similar.push_back(move);
        }
    }
    // "bc4" may be a bishop or a pawn: the exact spelling decided above, so here it has to be clear
    return similar.size() == 1 ? std::optional<Move>(similar.front()) : std::nullopt;
}

std::string lineToSan(Board board, const std::vector<Move>& moves, std::size_t limit) {
    std::string line;
    for (std::size_t index = 0; index < std::min(limit, moves.size()) && board.isLegal(moves[index]); ++index) {
        const bool white = board.sideToMove() == Color::White;
        line += line.empty() ? "" : " ";
        if (white || index == 0) {
            line += std::to_string(board.fullmoveNumber()) + (white ? ". " : "... ");
        }
        line += tempo::core::moveToSan(moves[index], board);
        board.makeMove(moves[index]);
    }
    return line;
}

GameRecord::GameRecord() : GameRecord(tempo::core::standardRules().initialBoard()) {}

GameRecord::GameRecord(Board start) {
    boards_.push_back(std::make_shared<const Board>(std::move(start)));
}

std::vector<Move> GameRecord::movesUntil(int ply) const {
    return {moves_.begin(), moves_.begin() + ply};
}

void GameRecord::play(const Move& move) {
    sans_.push_back(tempo::core::moveToSan(move, last()));
    moves_.push_back(move);
    boards_.push_back(std::make_shared<const Board>(last().afterMove(move)));
    resultOverride.clear();
}

void GameRecord::truncate(int length) {
    const auto size = static_cast<std::size_t>(length);
    if (size >= moves_.size()) {
        return;
    }
    moves_.resize(size);
    sans_.resize(size);
    boards_.resize(size + 1);
    resultOverride.clear();
}

std::string GameRecord::ending(int ply) const {
    switch (at(ply).result()) {
    case GameResult::WhiteWinsCheckmate:
        return "White wins by checkmate";
    case GameResult::BlackWinsCheckmate:
        return "Black wins by checkmate";
    case GameResult::DrawStalemate:
        return "Draw by stalemate";
    case GameResult::DrawInsufficientMaterial:
        return "Draw, no side can checkmate";
    case GameResult::DrawThreefoldRepetition:
    case GameResult::DrawFivefoldRepetition:
        return "Draw by repetition";
    case GameResult::DrawFiftyMoveRule:
    case GameResult::DrawSeventyFiveMoveRule:
        return "Draw by the fifty-move rule";
    case GameResult::Ongoing:
        break;
    }
    if (ply < length() || resultOverride.empty()) {
        return "";
    }
    return resultOverride == "1-0"   ? "White wins, Black resigned"
           : resultOverride == "0-1" ? "Black wins, White resigned"
                                     : "Draw agreed";
}

std::string GameRecord::result() const {
    if (!resultOverride.empty()) {
        return resultOverride;
    }
    const std::string why = ending(length());
    return why.empty()                  ? "*"
           : why.rfind("White", 0) == 0 ? "1-0"
           : why.rfind("Black", 0) == 0 ? "0-1"
                                        : "1/2-1/2";
}

std::string GameRecord::toPgn() const {
    char date[16];
    const std::time_t now = std::time(nullptr);
    std::strftime(date, sizeof(date), "%Y.%m.%d", std::localtime(&now));

    tempo::pgn::ImportedGame game;
    game.initialBoard = at(0);
    game.resultToken = result();
    game.tags = {{"Event", "Tempo game"}, {"Site", "?"},     {"Date", date},
                 {"Round", "-"},          {"White", white}, {"Black", black}};
    for (int ply = 0; ply < length(); ++ply) {
        tempo::pgn::ImportedMoveNode node;
        node.move = move(ply);
        node.san = san(ply);
        game.mainline.moves.push_back(std::move(node));
    }
    return tempo::pgn::write(game);
}

tempo::core::Expected<GameRecord, std::string> GameRecord::fromPgn(std::string_view text) {
    const tempo::pgn::PgnFile file = tempo::pgn::readFile(text);
    if (file.games.empty()) {
        return file.problems.front().message;
    }
    const tempo::pgn::ImportedGame& source = file.games.front();
    GameRecord game(source.initialBoard);
    for (const tempo::pgn::TagPair& tag : source.tags) {
        if (tag.name == "White") {
            game.white = tag.value;
        } else if (tag.name == "Black") {
            game.black = tag.value;
        }
    }
    for (const tempo::pgn::ImportedMoveNode& node : source.mainline.moves) {
        game.play(node.move);
    }
    if (source.resultToken != "*" && game.ending(game.length()).empty()) {
        game.resultOverride = source.resultToken;
    }
    return game;
}

}  // namespace tempo::tui
