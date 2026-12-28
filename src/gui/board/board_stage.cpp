#include "gui/board/board_stage.hpp"

#include <algorithm>

#include "gui/board/board_widget.hpp"
#include "gui/board/eval_bar.hpp"
#include "gui/board/player_strip.hpp"

namespace tempo::gui {
namespace {

constexpr int kMargin = 10;
constexpr int kStripGap = 4;
constexpr int kEvalWidth = 12;
constexpr int kEvalGap = 8;
constexpr int kPlayerWidth = 170;
constexpr int kPlayerHeight = 108;
constexpr int kPlayerGap = 14;
constexpr int kMinimumBoardSide = 320;

}  // namespace

BoardStage::BoardStage(QWidget* parent)
    : QWidget(parent),
      board_(new BoardWidget(this)),
      evalBar_(new EvalBar(this)),
      topStrip_(new PlayerStrip(this)),
      bottomStrip_(new PlayerStrip(this)) {
    evalBar_->hide();
}

BoardWidget* BoardStage::board() const {
    return board_;
}

EvalBar* BoardStage::evalBar() const {
    return evalBar_;
}

PlayerStrip* BoardStage::topStrip() const {
    return topStrip_;
}

PlayerStrip* BoardStage::bottomStrip() const {
    return bottomStrip_;
}

void BoardStage::setBoardScalePercent(int percent) {
    scalePercent_ = std::clamp(percent, 60, 100);
    arrange();
}

int BoardStage::widthForStageHeight(int height, bool playersBeside) const {
    const int evalRoom = kEvalWidth + kEvalGap;
    if (playersBeside) {
        return height + evalRoom + kPlayerGap + kPlayerWidth;
    }
    const int strips = 2 * (topStrip_->sizeHint().height() + kStripGap);
    return height - strips + 2 * evalRoom;
}

QSize BoardStage::minimumSizeHint() const {
    const int strips = 2 * (topStrip_->sizeHint().height() + kStripGap);
    return QSize(
        kMinimumBoardSide + 2 * (kMargin + kEvalWidth + kEvalGap),
        kMinimumBoardSide + 2 * kMargin + strips);
}

void BoardStage::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    arrange();
}

int BoardStage::boardSideFor(const QSize& size, bool playersBeside) const {
    // The room for the evaluation bar is always kept, so the board does not jump when it appears.
    const int evalRoom = kEvalWidth + kEvalGap;
    const int strips = 2 * (topStrip_->sizeHint().height() + kStripGap);
    const int freeWidth = size.width() - 2 * kMargin -
        (playersBeside ? evalRoom + kPlayerGap + kPlayerWidth : 2 * evalRoom);
    const int freeHeight = size.height() - 2 * kMargin - (playersBeside ? 0 : strips);
    return std::max(8, std::min(freeWidth, freeHeight) * scalePercent_ / 100 / 8 * 8);
}

void BoardStage::arrange() {
    const bool beside = boardSideFor(size(), true) > boardSideFor(size(), false);
    const int side = boardSideFor(size(), beside);
    const int evalRoom = kEvalWidth + kEvalGap;
    const int top = (height() - side) / 2;
    int left = (width() - side) / 2;
    topStrip_->setShape(beside ? PlayerStrip::Shape::NameFirst : PlayerStrip::Shape::Line);
    bottomStrip_->setShape(beside ? PlayerStrip::Shape::PiecesFirst : PlayerStrip::Shape::Line);
    if (beside) {
        const int all = evalRoom + side + kPlayerGap + kPlayerWidth;
        left = (width() - all) / 2 + evalRoom;
        const int players = left + side + kPlayerGap;
        topStrip_->setGeometry(players, top, kPlayerWidth, kPlayerHeight);
        bottomStrip_->setGeometry(players, top + side - kPlayerHeight, kPlayerWidth, kPlayerHeight);
    } else {
        const int stripHeight = topStrip_->sizeHint().height();
        topStrip_->setGeometry(left, top - kStripGap - stripHeight, side, stripHeight);
        bottomStrip_->setGeometry(left, top + side + kStripGap, side, stripHeight);
    }
    board_->setGeometry(left, top, side, side);
    evalBar_->setGeometry(left - evalRoom, top, kEvalWidth, side);
}

}  // namespace tempo::gui
