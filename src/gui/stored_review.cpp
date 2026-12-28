#include "gui/stored_review.hpp"

#include <algorithm>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "core/notation.hpp"

namespace tempo::gui {
namespace {

using tempo::core::Board;
using tempo::core::Move;
using tempo::engine::SearchScore;
using tempo::engine::SearchScoreKind;

QString movesText(Board board, const std::vector<Move>& moves) {
    QStringList words;
    for (const Move& move : moves) {
        words.push_back(QString::fromStdString(tempo::core::moveToUci(move, board)));
        board.makeMove(move);
    }
    return words.join(' ');
}

std::vector<Move> movesFrom(Board board, const QString& text) {
    std::vector<Move> moves;
    for (const QString& word : text.split(' ', Qt::SkipEmptyParts)) {
        const auto move = tempo::core::moveFromUci(word.toStdString(), board);
        if (!move.hasValue()) {
            break;
        }
        moves.push_back(move.value());
        board.makeMove(move.value());
    }
    return moves;
}

/// "35" for a third of a pawn, "#-3" for a checkmate.
QString scoreText(const SearchScore& score) {
    return (score.kind == SearchScoreKind::Mate ? QStringLiteral("#") : QString()) + QString::number(score.value);
}

SearchScore scoreFrom(const QString& text) {
    return text.startsWith('#') ? SearchScore{SearchScoreKind::Mate, text.mid(1).toInt()}
                                : SearchScore{SearchScoreKind::Centipawns, text.toInt()};
}

QJsonObject written(const Board& board, const ReviewedPosition& position) {
    QJsonObject object{{"score", scoreText(position.scoreForWhite)}};
    if (!position.bestLine.empty()) {
        object.insert("line", movesText(board, position.bestLine));
    }
    if (position.secondForWhite.has_value()) {
        object.insert("second", scoreText(*position.secondForWhite));
    }
    return object;
}

ReviewedPosition read(const Board& board, const QJsonObject& object) {
    ReviewedPosition position{scoreFrom(object.value("score").toString()), movesFrom(board, object.value("line").toString()), {}};
    if (object.contains("second")) {
        position.secondForWhite = scoreFrom(object.value("second").toString());
    }
    return position;
}

}  // namespace

QByteArray storedReview(const GameTab& tab) {
    QJsonObject stored;
    if (!tab.review.isEmpty() && tab.review.isComplete()) {
        QJsonArray positions;
        for (std::size_t ply = 0; ply < tab.review.boards().size(); ++ply) {
            positions.push_back(written(tab.review.boards()[ply], *tab.review.position(static_cast<int>(ply))));
        }
        stored.insert("game", positions);
    }
    QJsonArray tried;
    const Board& start = tab.tree.node(tempo::pgn::GameTree::kStart).board;
    for (const auto& [node, evaluation] : tab.evaluations) {
        if (tab.tree.existing(node) != node || tab.evaluationAt(node) != &evaluation.position) {
            continue;
        }
        QJsonObject object = written(tab.tree.node(node).board, evaluation.position);
        object.insert("moves", movesText(start, tab.tree.movesTo(node)));
        tried.push_back(object);
    }
    if (!tried.isEmpty()) {
        stored.insert("tried", tried);
    }
    return stored.isEmpty() ? QByteArray() : QJsonDocument(stored).toJson(QJsonDocument::Compact);
}

void restoreReview(GameTab& tab, const QByteArray& stored) {
    const QJsonObject root = QJsonDocument::fromJson(stored).object();
    const QJsonArray positions = root.value("game").toArray();
    if (positions.size() == tab.tree.gameLength() + 1) {
        const Board& start = tab.tree.node(tempo::pgn::GameTree::kStart).board;
        tab.review = GameReview(start, tab.tree.movesTo(tab.tree.lastGameNode()));
        for (int ply = 0; ply < positions.size(); ++ply) {
            tab.review.setPosition(
                ply, read(tab.review.boards()[static_cast<std::size_t>(ply)], positions[ply].toObject()));
        }
    }
    for (const auto& entry : root.value("tried").toArray()) {
        const QJsonObject object = entry.toObject();
        int node = tempo::pgn::GameTree::kStart;
        const Board& start = tab.tree.node(node).board;
        const std::vector<Move> moves = movesFrom(start, object.value("moves").toString());
        for (const Move& move : moves) {
            const std::vector<int>& children = tab.tree.node(node).children;
            const auto next = std::find_if(children.begin(), children.end(),
                [&](int child) { return tab.tree.node(child).move == move; });
            if (next == children.end()) {
                node = -1;
                break;
            }
            node = *next;
        }
        if (node >= 0) {
            tab.setEvaluation(node, read(tab.tree.node(node).board, object));
        }
    }
}

}  // namespace tempo::gui
