#include "gui/panels/review_panel.hpp"

#include <QEvent>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

#include "gui/panels/eval_graph.hpp"
#include "gui/practice.hpp"
#include "gui/rating_icon.hpp"

namespace tempo::gui {
namespace {

using tempo::core::Color;

constexpr int kGraphHeight = 96;
constexpr int kIconSide = 22;

}  // namespace

ReviewStarter::ReviewStarter(QWidget* parent) : QWidget(parent) {
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    start_ = new QPushButton(QStringLiteral("Review Game"), this);
    start_->setToolTip(QStringLiteral("Let the engine check and rate every move"));
    label_ = new QLabel(this);
    label_->setProperty("tempoRole", "secondary");
    stop_ = new QPushButton(QStringLiteral("Stop"), this);
    layout->addWidget(start_);
    layout->addWidget(label_, 1);
    layout->addWidget(stop_);
    layout->addStretch(0);
    connect(start_, &QPushButton::clicked, this, &ReviewStarter::reviewRequested);
    connect(stop_, &QPushButton::clicked, this, &ReviewStarter::reviewStopped);
    setProgress({}, false);
}

void ReviewStarter::setProgress(const ReviewProgress& progress, bool offer) {
    start_->setVisible(offer && !progress.running);
    label_->setVisible(progress.running);
    stop_->setVisible(progress.running);
    label_->setText(QStringLiteral("Checking the moves: %1 of %2").arg(progress.done).arg(progress.total));
    setVisible(offer || progress.running);
}

ReviewPanel::ReviewPanel(QWidget* parent) : QWidget(parent) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    outer->addWidget(scroll);
    auto* content = new QWidget(scroll);
    scroll->setWidget(content);
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    graph_ = new EvalGraph(content);
    graph_->setFixedHeight(kGraphHeight);
    layout->addWidget(graph_);
    connect(graph_, &EvalGraph::plySelected, this, &ReviewPanel::plySelected);
    hint_ = new QLabel(content);
    hint_->setProperty("tempoRole", "secondary");
    hint_->setWordWrap(true);
    layout->addWidget(hint_);
    starter_ = new ReviewStarter(content);
    layout->addWidget(starter_);
    connect(starter_, &ReviewStarter::reviewRequested, this, &ReviewPanel::reviewRequested);
    connect(starter_, &ReviewStarter::reviewStopped, this, &ReviewPanel::reviewStopped);

    card_ = new QFrame(content);
    card_->setProperty("tempoRole", "card");
    layout->addWidget(card_);
    layout->addStretch(1);
    auto* cardLayout = new QVBoxLayout(card_);
    cardLayout->setContentsMargins(14, 12, 14, 14);
    cardLayout->setSpacing(8);

    auto* header = new QHBoxLayout;
    QFont large = font();
    large.setPointSizeF(large.pointSizeF() * 1.6);
    large.setBold(true);
    for (const Color color : {Color::White, Color::Black}) {
        Side& side = sideOf(color);
        side.nameLabel = new QLabel(card_);
        side.nameLabel->setTextFormat(Qt::PlainText);
        side.accuracy = new QLabel(card_);
        side.accuracy->setFont(large);
        side.accuracy->setAccessibleName(
            color == Color::White ? QStringLiteral("Accuracy of White") : QStringLiteral("Accuracy of Black"));
    }
    auto* accuracy = new QLabel(QStringLiteral("Accuracy"), card_);
    accuracy->setProperty("tempoRole", "muted");
    accuracy->setToolTip(QStringLiteral("100% means that no move gave anything away. Forced moves don't count."));
    header->addWidget(sideOf(Color::White).nameLabel);
    header->addWidget(sideOf(Color::White).accuracy);
    header->addStretch(1);
    header->addWidget(accuracy);
    header->addStretch(1);
    header->addWidget(sideOf(Color::Black).nameLabel);
    header->addWidget(sideOf(Color::Black).accuracy);
    cardLayout->addLayout(header);
    auto* line = new QFrame(card_);
    line->setProperty("tempoRole", "line");
    line->setFixedHeight(1);
    cardLayout->addWidget(line);

    auto* grid = new QGridLayout;
    grid->setVerticalSpacing(1);
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(4, 1);
    for (std::size_t row = 0; row < std::size(kEngineRatings); ++row) {
        const MoveRating rating = kEngineRatings[row];
        auto* icon = new QLabel(card_);
        icon->setPixmap(ratingPixmap(rating, kIconSide, 3.0));
        auto* name = new QLabel(ratingName(rating), card_);
        grid->addWidget(icon, static_cast<int>(row), 2);
        grid->addWidget(name, static_cast<int>(row), 3);
        for (const Color color : {Color::White, Color::Black}) {
            auto* count = new QToolButton(card_);
            count->setMinimumWidth(44);
            count->setAccessibleName(QStringLiteral("%1 moves of %2").arg(
                ratingName(rating), color == Color::White ? QStringLiteral("White") : QStringLiteral("Black")));
            sideOf(color).counts[row] = count;
            grid->addWidget(count, static_cast<int>(row), color == Color::White ? 0 : 5);
            connect(count, &QToolButton::clicked, this, [this, color, rating]() { showNext(color, rating); });
        }
    }
    cardLayout->addLayout(grid);

    auto* buttons = new QHBoxLayout;
    for (const Color color : {Color::White, Color::Black}) {
        auto* button = new QPushButton(card_);
        button->setToolTip(QStringLiteral("Go through these mistakes and find better moves"));
        button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        buttons->addWidget(button, 1);
        sideOf(color).practice = button;
        connect(button, &QPushButton::clicked, this, [this, color]() { emit practiceRequested(color); });
    }
    cardLayout->addLayout(buttons);
    setPlayers(QStringLiteral("White"), QStringLiteral("Black"));
    setReview({}, {}, false);
}

ReviewPanel::Side& ReviewPanel::sideOf(Color color) {
    return sides_[color == Color::White ? 0 : 1];
}

void ReviewPanel::setPlayers(const QString& white, const QString& black) {
    sideOf(Color::White).name = white;
    sideOf(Color::Black).name = black;
    for (Side& side : sides_) {
        side.nameLabel->setText(side.nameLabel->fontMetrics().elidedText(side.name, Qt::ElideRight, 110));
        side.nameLabel->setToolTip(side.name);
        const QString learner = side.practice->fontMetrics().elidedText(side.name, Qt::ElideRight, 80);
        side.practice->setText(QStringLiteral("Learn from %1's mistakes").arg(learner).replace('&', "&&"));
        side.practice->setAccessibleName(QStringLiteral("Learn from %1's mistakes").arg(side.name));
    }
}

void ReviewPanel::setReview(const GameReview& review, const ReviewProgress& progress, bool offer) {
    review_ = review;
    running_ = progress.running;
    const bool empty = review.isEmpty();
    graph_->setVisible(!empty);
    graph_->setReview(review);
    card_->setVisible(!empty);
    hint_->setVisible(empty);
    hint_->setText(offer
        ? QStringLiteral("The engine looks at every move of the game and rates it, from brilliant to blunder.")
        : QStringLiteral("A review rates every move of a finished game. Play or open a game first."));
    starter_->setProgress(progress, offer);
    fill(Color::White);
    fill(Color::Black);
}

void ReviewPanel::fill(Color color) {
    const PlayerReview player = review_.player(color);
    Side& side = sideOf(color);
    side.accuracy->setText(
        player.accuracy.has_value() ? QStringLiteral("%1%").arg(qRound(*player.accuracy)) : QStringLiteral("\u2013"));
    for (std::size_t row = 0; row < std::size(kEngineRatings); ++row) {
        const MoveRating rating = kEngineRatings[row];
        const int count = player.count(rating);
        QToolButton* button = side.counts[row];
        button->setText(QString::number(count));
        button->setEnabled(count > 0);
        button->setCursor(count > 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        button->setToolTip(count > 0 ? QStringLiteral("Show the next one") : QString());
        button->setStyleSheet(count > 0
            ? QStringLiteral("QToolButton { color: %1; font-weight: 700; padding: 3px 9px; }").arg(ratingTextColor(rating).name())
            : QStringLiteral("QToolButton { padding: 3px 9px; }"));
    }
    side.practice->setVisible(!running_ && !Practice::mistakes(review_, color).empty());
}

QString ReviewPanel::countText(Color color, MoveRating rating) const {
    for (std::size_t row = 0; row < std::size(kEngineRatings); ++row) {
        if (kEngineRatings[row] == rating) {
            return sides_[color == Color::White ? 0 : 1].counts[row]->text();
        }
    }
    return {};
}

void ReviewPanel::setCurrentPly(int ply) {
    currentPly_ = ply;
    graph_->setCurrentPly(ply);
}

void ReviewPanel::showNext(Color color, MoveRating rating) {
    const int last = static_cast<int>(review_.moves().size());
    for (int step = 1; step <= last + 1; ++step) {
        const int ply = (currentPly_ + step) % (last + 1);
        if (ply > 0 && review_.rating(ply) == rating &&
            review_.boards()[static_cast<std::size_t>(ply - 1)].sideToMove() == color) {
            emit plySelected(ply);
            return;
        }
    }
}

void ReviewPanel::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);
    // The colours of the numbers belong to the theme.
    if (event->type() == QEvent::PaletteChange && card_ != nullptr) {
        fill(Color::White);
        fill(Color::Black);
    }
}

}  // namespace tempo::gui
