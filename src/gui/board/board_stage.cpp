#include "gui/board/board_stage.hpp"

#include <algorithm>

#include "gui/board/board_widget.hpp"
#include "gui/board/eval_bar.hpp"
#include "gui/board/player_strip.hpp"

namespace tempo::gui {
namespace {

constexpr int kMargin = 10;
constexpr int kStripGap = 4;
constexpr int kEvalWidth = 18;
constexpr int kEvalGap = 8;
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

int BoardStage::widthForStageHeight(int height) const {
    const int strips = 2 * (topStrip_->sizeHint().height() + kStripGap);
    return height - strips + 2 * (kEvalWidth + kEvalGap);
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

int BoardStage::boardSideFor(const QSize& size) const {
    // The room for the evaluation bar is always kept, so the board does not jump when it appears.
    const int strips = 2 * (topStrip_->sizeHint().height() + kStripGap);
    const int free = std::min(
        size.width() - 2 * (kMargin + kEvalWidth + kEvalGap),
        size.height() - 2 * kMargin - strips);
    return std::max(8, free * scalePercent_ / 100 / 8 * 8);
}

void BoardStage::arrange() {
    const int side = boardSideFor(size());
    const int stripHeight = topStrip_->sizeHint().height();
    const int left = (width() - side) / 2;
    const int top = (height() - side) / 2;
    topStrip_->setGeometry(left, top - kStripGap - stripHeight, side, stripHeight);
    board_->setGeometry(left, top, side, side);
    bottomStrip_->setGeometry(left, top + side + kStripGap, side, stripHeight);
    evalBar_->setGeometry(left - kEvalGap - kEvalWidth, top, kEvalWidth, side);
}

}  // namespace tempo::gui
