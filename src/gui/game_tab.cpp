#include "gui/game_tab.hpp"

#include "core/variant.hpp"

namespace tempo::gui {

using tempo::core::Color;
using tempo::match::GameOutcome;
using tempo::match::PlayerKind;

void GameTab::syncTree() {
    tree.setGame(request.startPosition.board, state.snapshot.moves);
    node = tree.existing(node);
}

bool GameTab::atGameEnd() const {
    return node == tree.lastGameNode();
}

bool GameTab::isRecord() const {
    return managed || (importedGame.has_value() && !state.snapshot.moves.empty());
}

bool GameTab::isRunning() const {
    return managed && state.snapshot.result.outcome == GameOutcome::Ongoing;
}

std::optional<Color> GameTab::humanSide() const {
    const bool whiteHuman = request.white.kind == PlayerKind::Human;
    if (whiteHuman == (request.black.kind == PlayerKind::Human)) {
        return std::nullopt;
    }
    return whiteHuman ? Color::White : Color::Black;
}

bool GameTab::isHotseat() const {
    return request.white.kind == PlayerKind::Human && request.black.kind == PlayerKind::Human;
}

bool GameTab::isYourTurn() const {
    return isRunning() && humanSide().has_value() && state.interactive;
}

bool GameTab::isUntouched() const {
    return !managed && state.snapshot.moves.empty() && drawings.empty() && !importedGame.has_value() &&
        request.startPosition.board.zobrist() == tempo::core::standardRules().initialBoard().zobrist();
}

QString GameTab::title() const {
    const QString white = QString::fromStdString(request.white.name.empty() ? "White" : request.white.name);
    const QString black = QString::fromStdString(request.black.name.empty() ? "Black" : request.black.name);
    QString text;
    if (const std::optional<Color> human = humanSide()) {
        text = QStringLiteral("vs %1").arg(*human == Color::White ? black : white);
    } else if (!managed && !importedGame.has_value() && request.white.kind == PlayerKind::Human) {
        return QStringLiteral("Free board");
    } else {
        text = QStringLiteral("%1 \u2013 %2").arg(white, black);
    }
    switch (state.snapshot.result.outcome) {
    case GameOutcome::WhiteWin:
        return text + QStringLiteral("  1\u20130");
    case GameOutcome::BlackWin:
        return text + QStringLiteral("  0\u20131");
    case GameOutcome::Draw:
        return text + (state.snapshot.result.termination == tempo::match::GameTermination::Stopped
            ? QStringLiteral("  stopped") : QStringLiteral("  \u00bd\u2013\u00bd"));
    default:
        return text;
    }
}

}  // namespace tempo::gui
