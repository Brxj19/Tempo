#include "gui/analysis_text.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include <QStringList>

#include "core/notation.hpp"

namespace tempo::gui {
namespace {

constexpr int kEqualCentipawns = 50;
constexpr int kSlightCentipawns = 100;
constexpr int kClearCentipawns = 300;

QString sideName(bool white) {
    return white ? QStringLiteral("White") : QStringLiteral("Black");
}

}  // namespace

QString verdictText(const tempo::engine::SearchScore& scoreForWhite) {
    const QString side = sideName(scoreForWhite.value > 0);
    const int size = std::abs(scoreForWhite.value);
    if (scoreForWhite.kind == tempo::engine::SearchScoreKind::Mate) {
        return size == 1 ? QStringLiteral("%1 can checkmate in 1 move.").arg(side)
                         : QStringLiteral("%1 can force checkmate in %2 moves.").arg(side).arg(size);
    }
    if (size < kEqualCentipawns) {
        return QStringLiteral("The position is equal.");
    }
    if (size < kSlightCentipawns) {
        return QStringLiteral("%1 is slightly better.").arg(side);
    }
    if (size < kClearCentipawns) {
        return QStringLiteral("%1 is clearly better.").arg(side);
    }
    return QStringLiteral("%1 is winning.").arg(side);
}

QString shortScore(const tempo::engine::SearchScore& scoreForWhite) {
    if (scoreForWhite.kind == tempo::engine::SearchScoreKind::Mate) {
        return QStringLiteral("#%1").arg(scoreForWhite.value);
    }
    const long tenths = std::lround(scoreForWhite.value / 10.0);
    return QStringLiteral("%1%2")
        .arg(tenths > 0 ? QStringLiteral("+") : QString())
        .arg(static_cast<double>(tenths) / 10.0, 0, 'f', 1);
}

QString numberedLine(
    const tempo::core::Board& board,
    const std::vector<tempo::core::Move>& moves,
    std::size_t limit) {
    tempo::core::Board probe = board;
    QStringList words;
    for (std::size_t index = 0; index < std::min(limit, moves.size()); ++index) {
        const bool white = probe.sideToMove() == tempo::core::Color::White;
        if (white || index == 0) {
            words.push_back(QStringLiteral("%1%2").arg(probe.fullmoveNumber()).arg(white ? "." : "..."));
        }
        words.push_back(QString::fromStdString(tempo::core::moveToSan(moves[index], probe)));
        probe.makeMove(moves[index]);
    }
    return words.join(' ');
}

QString finishedText(const tempo::core::Board& board) {
    if (!board.legalMoves().empty()) {
        return {};
    }
    const bool whiteToMove = board.sideToMove() == tempo::core::Color::White;
    return board.isInCheck(board.sideToMove())
        ? QStringLiteral("Checkmate. %1 won.").arg(sideName(!whiteToMove))
        : QStringLiteral("Stalemate. The game is a draw.");
}

std::optional<tempo::core::Board> boardAfterPass(const tempo::core::Board& board) {
    if (board.isInCheck(board.sideToMove())) {
        return std::nullopt;
    }
    QStringList fields = QString::fromStdString(board.toFen()).split(' ');
    if (fields.size() != 6) {
        return std::nullopt;
    }
    fields[1] = board.sideToMove() == tempo::core::Color::White ? QStringLiteral("b") : QStringLiteral("w");
    fields[3] = QStringLiteral("-");
    const auto passed = tempo::core::Board::fromFen(fields.join(' ').toStdString());
    if (!passed.hasValue() || passed.value().legalMoves().empty()) {
        return std::nullopt;
    }
    return passed.value();
}

}  // namespace tempo::gui
