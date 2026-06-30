#include <QApplication>
#include <QMouseEvent>
#include <QPoint>

#include "core/variant.hpp"
#include "gui/board/board_widget.hpp"

namespace {

QPoint squareCenter(tempo::core::Square square, bool flipped = false) {
    constexpr int kWidgetSize = 640;
    constexpr int kMargin = 24;
    constexpr double kBoardScale = 0.92;
    const int availableSide = kWidgetSize - kMargin * 2;
    const int side = static_cast<int>(availableSide * kBoardScale);
    const int left = (kWidgetSize - side) / 2;
    const int top = (kWidgetSize - side) / 2;
    const int squareSize = side / 8;
    const int file = tempo::core::fileOf(square);
    const int rank = tempo::core::rankOf(square);
    const int orientedFile = flipped ? 7 - file : file;
    const int orientedRank = flipped ? rank : 7 - rank;
    return QPoint(
        left + orientedFile * squareSize + squareSize / 2,
        top + orientedRank * squareSize + squareSize / 2);
}

void click(tempo::gui::BoardWidget& widget, tempo::core::Square square) {
    const QPoint pos = squareCenter(square);
    QMouseEvent press(
        QEvent::MouseButtonPress,
        pos,
        widget.mapToGlobal(pos),
        Qt::LeftButton,
        Qt::LeftButton,
        Qt::NoModifier);
    QApplication::sendEvent(&widget, &press);

    QMouseEvent release(
        QEvent::MouseButtonRelease,
        pos,
        widget.mapToGlobal(pos),
        Qt::LeftButton,
        Qt::NoButton,
        Qt::NoModifier);
    QApplication::sendEvent(&widget, &release);
}

}  // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    tempo::gui::BoardWidget widget;
    widget.resize(640, 640);
    widget.setBoard(tempo::core::standardRules().initialBoard());
    widget.setLegalMoves(tempo::core::standardRules().initialBoard().legalMoves());
    widget.setInteractive(true);
    widget.setInteractionMode(tempo::gui::BoardWidget::InteractionMode::Play);
    widget.show();
    QApplication::processEvents();

    bool moveEmitted = false;
    tempo::core::Move emittedMove;
    QObject::connect(
        &widget,
        &tempo::gui::BoardWidget::moveRequested,
        &widget,
        [&](const tempo::core::Move& move, bool) {
            moveEmitted = true;
            emittedMove = move;
        });

    click(widget, tempo::core::Square::E2);

    // Real game refreshes call this every clock tick. It must not cancel selection.
    widget.setInteractionMode(tempo::gui::BoardWidget::InteractionMode::Play);

    click(widget, tempo::core::Square::E4);

    if (!moveEmitted) {
        return 1;
    }

    return emittedMove.from == tempo::core::Square::E2 &&
        emittedMove.to == tempo::core::Square::E4
        ? 0
        : 2;
}
