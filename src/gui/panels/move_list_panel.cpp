#include "gui/panels/move_list_panel.hpp"

#include <algorithm>

#include <QAction>
#include <QEvent>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include "gui/analysis_text.hpp"
#include "gui/panels/eval_graph.hpp"
#include "gui/panels/opening_label.hpp"
#include "gui/panels/practice_card.hpp"
#include "gui/practice.hpp"
#include "gui/style_manager.hpp"

namespace tempo::gui {
namespace {

constexpr int kScoreRole = Qt::UserRole;

/// Puts the score of a move small and grey at the right end of its cell.
class MoveDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        QStyledItemDelegate::paint(painter, option, index);
        const QString score = index.data(kScoreRole).toString();
        if (score.isEmpty()) {
            return;
        }
        painter->save();
        QFont font = option.font;
        font.setPointSizeF(font.pointSizeF() * 0.85);
        painter->setFont(font);
        const bool selected = (option.state & QStyle::State_Selected) != 0;
        painter->setPen(selected ? QColor(Qt::white) : currentStyleTokens().textMuted);
        painter->drawText(option.rect.adjusted(0, 0, -10, 0), Qt::AlignRight | Qt::AlignVCenter, score);
        painter->restore();
    }
};

}  // namespace

MoveListPanel::MoveListPanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 8, 10, 8);
    layout->setSpacing(8);

    emptyLabel_ = new QLabel("No moves yet. Make the first move on the board, or start a new game.", this);
    emptyLabel_->setProperty("tempoRole", "secondary");
    emptyLabel_->setWordWrap(true);
    emptyActionButton_ = new QPushButton("New Game", this);
    connect(emptyActionButton_, &QPushButton::clicked, this, &MoveListPanel::newGameRequested);
    layout->addWidget(emptyLabel_);
    layout->addWidget(emptyActionButton_, 0, Qt::AlignLeft);

    openingLabel_ = new OpeningLabel(this);
    openingLabel_->hide();
    layout->addWidget(openingLabel_);

    table_ = new QTableWidget(this);
    table_->setColumnCount(2);
    table_->setHorizontalHeaderLabels({"White", "Black"});
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table_->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table_->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    table_->verticalHeader()->setDefaultSectionSize(28);
    table_->verticalHeader()->setDefaultAlignment(Qt::AlignRight | Qt::AlignVCenter);
    table_->verticalHeader()->setMinimumWidth(40);
    table_->setCornerButtonEnabled(false);
    table_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    table_->setSelectionBehavior(QAbstractItemView::SelectItems);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    table_->setAccessibleName(QStringLiteral("Move list"));
    table_->setAccessibleDescription(QStringLiteral("Use the arrow keys to review moves and press Enter to jump the board to the selected ply."));
    table_->setItemDelegate(new MoveDelegate(table_));
    layout->addWidget(table_, 1);

    reviewWidget_ = new QWidget(this);
    auto* reviewLayout = new QVBoxLayout(reviewWidget_);
    reviewLayout->setContentsMargins(0, 0, 0, 0);
    graph_ = new EvalGraph(reviewWidget_);
    whiteSummary_ = new QLabel(reviewWidget_);
    whiteSummary_->setAccessibleName(QStringLiteral("How White played"));
    blackSummary_ = new QLabel(reviewWidget_);
    blackSummary_->setAccessibleName(QStringLiteral("How Black played"));
    reviewLayout->setSpacing(4);
    reviewLayout->addWidget(graph_);
    const auto addPlayer = [&](QLabel* summary, tempo::core::Color side) {
        summary->setWordWrap(true);
        auto* button = new QPushButton(QStringLiteral("Learn"), reviewWidget_);
        button->setToolTip(QStringLiteral("Go through these mistakes and find better moves"));
        button->setAccessibleName(side == tempo::core::Color::White
            ? QStringLiteral("Learn from White's mistakes")
            : QStringLiteral("Learn from Black's mistakes"));
        connect(button, &QPushButton::clicked, this, [this, side]() { emit practiceRequested(side); });
        auto* line = new QHBoxLayout;
        line->addWidget(summary, 1);
        line->addWidget(button);
        reviewLayout->addLayout(line);
        return button;
    };
    whitePractice_ = addPlayer(whiteSummary_, tempo::core::Color::White);
    blackPractice_ = addPlayer(blackSummary_, tempo::core::Color::Black);
    layout->addWidget(reviewWidget_);
    connect(graph_, &EvalGraph::plySelected, this, &MoveListPanel::plySelected);

    practiceCard_ = new PracticeCard(this);
    practiceCard_->hide();
    layout->addWidget(practiceCard_, 1);

    reviewButton_ = new QPushButton(QStringLiteral("Review Game"), this);
    reviewButton_->setToolTip(QStringLiteral("Let the engine check every move and mark the mistakes"));
    layout->addWidget(reviewButton_, 0, Qt::AlignLeft);
    connect(reviewButton_, &QPushButton::clicked, this, &MoveListPanel::reviewRequested);
    progressWidget_ = new QWidget(this);
    auto* progressLayout = new QHBoxLayout(progressWidget_);
    progressLayout->setContentsMargins(0, 0, 0, 0);
    progressLabel_ = new QLabel(progressWidget_);
    progressLabel_->setProperty("tempoRole", "secondary");
    auto* stopButton = new QPushButton(QStringLiteral("Stop"), progressWidget_);
    progressLayout->addWidget(progressLabel_, 1);
    progressLayout->addWidget(stopButton);
    layout->addWidget(progressWidget_);
    connect(stopButton, &QPushButton::clicked, this, &MoveListPanel::reviewStopped);
    layout->addStretch(0);
    navigationLayout_ = new QHBoxLayout;
    navigationLayout_->setSpacing(4);
    layout->addLayout(navigationLayout_);

    connect(table_, &QTableWidget::currentCellChanged, this, [this](int row, int column, int, int) {
        if (row < 0 || column < 0 || table_->item(row, column) == nullptr) {
            return;
        }
        const Row& clicked = rows_[static_cast<std::size_t>(row)];
        if (!clicked.note) {
            emit plySelected(clicked.ply + column);
        }
    });

    updateReviewWidgets(false, false);
    updateEmptyState(true);
}

void MoveListPanel::setNavigationActions(const QList<QAction*>& actions) {
    for (QAction* action : actions) {
        auto* button = new QToolButton(this);
        button->setDefaultAction(action);
        button->setToolButtonStyle(Qt::ToolButtonIconOnly);
        button->setIconSize(QSize(20, 20));
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        button->setFocusPolicy(Qt::TabFocus);
        navigationLayout_->addWidget(button);
    }
}

void MoveListPanel::setMoves(const std::vector<tempo::match::MoveRecord>& moves) {
    sans_.clear();
    for (const tempo::match::MoveRecord& record : moves) {
        sans_.push_back(QString::fromStdString(record.san));
    }
    updateRows();
    updateEmptyState(moves.empty());
}

void MoveListPanel::setOpening(const std::optional<tempo::pgn::OpeningName>& opening) {
    openingLabel_->setOpening(opening);
    openingLabel_->setVisible(!sans_.empty());
}

void MoveListPanel::setReview(const GameReview& review, bool running, bool offer) {
    review_ = review;
    updateRows();
    updateReviewWidgets(running, offer);
}

void MoveListPanel::setPractice(const Practice* practice) {
    if (practice == nullptr) {
        practiceCard_->hide();
        return;
    }
    openingLabel_->hide();
    table_->hide();
    reviewWidget_->hide();
    practiceCard_->setPractice(*practice);
}

PracticeCard* MoveListPanel::practiceCard() const {
    return practiceCard_;
}

void MoveListPanel::updateRows() {
    std::vector<Row> rows;
    for (int ply = 1; ply <= static_cast<int>(sans_.size()); ply += 2) {
        rows.push_back({ply, false});
        for (const int noted : {ply, ply + 1}) {
            if (review_.verdict(noted) != MoveVerdict::Fine) {
                rows.push_back({noted, true});
            }
        }
    }

    const QSignalBlocker blocker(table_);
    // Rows that stay the same are left alone, so a long game stays quick.
    const auto change = std::mismatch(rows.begin(), rows.end(), rows_.begin(), rows_.end(), [](Row a, Row b) {
        return a.ply == b.ply && a.note == b.note;
    });
    const int kept = static_cast<int>(change.first - rows.begin());
    rows_ = std::move(rows);
    if (kept < table_->rowCount()) {
        table_->setRowCount(kept);
    }
    table_->setRowCount(static_cast<int>(rows_.size()));
    for (int index = 0; index < static_cast<int>(rows_.size()); ++index) {
        fillRow(index);
    }
}

void MoveListPanel::fillRow(int index) {
    const Row row = rows_[static_cast<std::size_t>(index)];
    if (row.note) {
        auto* note = qobject_cast<QPushButton*>(table_->cellWidget(index, 0));
        if (note == nullptr) {
            // The keyboard steps from move to move and passes over the notes.
            for (const int column : {0, 1}) {
                auto* item = new QTableWidgetItem;
                item->setFlags(Qt::NoItemFlags);
                table_->setItem(index, column, item);
            }
            table_->setVerticalHeaderItem(index, new QTableWidgetItem(QString()));
            table_->setSpan(index, 0, 1, 2);
            note = new QPushButton(table_);
            note->setFocusPolicy(Qt::NoFocus);
            note->setCursor(Qt::PointingHandCursor);
            note->setToolTip(QStringLiteral("Show the position before this move and what was better"));
            connect(note, &QPushButton::clicked, this, [this, ply = row.ply]() { emit plySelected(ply - 1); });
            table_->setCellWidget(index, 0, note);
            table_->setRowHeight(index, 2 * note->fontMetrics().height() + 12);
        }
        note->setText(review_.note(row.ply) + '\n' + review_.betterLine(row.ply));
        note->setStyleSheet(QStringLiteral(
            "QPushButton { text-align: left; border: none; border-left: 3px solid %1; border-radius: 0;"
            " padding: 3px 8px; background: transparent; color: %1; }").arg(verdictColor(review_.verdict(row.ply)).name()));
        return;
    }

    if (table_->verticalHeaderItem(index) == nullptr) {
        table_->setVerticalHeaderItem(index, new QTableWidgetItem(QString::number((row.ply + 1) / 2)));
    }
    for (const int column : {0, 1}) {
        const int ply = row.ply + column;
        if (ply > static_cast<int>(sans_.size())) {
            delete table_->takeItem(index, column);
            continue;
        }
        const MoveVerdict verdict = review_.verdict(ply);
        const QString text = sans_[static_cast<std::size_t>(ply - 1)] + verdictMark(verdict);
        const auto& position = review_.position(ply);
        const QString score = position.has_value() ? shortScore(position->scoreForWhite) : QString();
        QTableWidgetItem* item = table_->item(index, column);
        if (item == nullptr) {
            item = new QTableWidgetItem;
            table_->setItem(index, column, item);
        }
        if (item->text() != text) {
            item->setText(text);
        }
        if (item->data(kScoreRole).toString() != score) {
            item->setData(kScoreRole, score);
        }
        const QBrush brush = verdict == MoveVerdict::Fine ? QBrush() : QBrush(verdictColor(verdict));
        if (item->foreground() != brush) {
            item->setForeground(brush);
        }
    }
}

void MoveListPanel::updateReviewWidgets(bool running, bool offer) {
    reviewButton_->setVisible(offer && !running);
    progressWidget_->setVisible(running);
    progressLabel_->setText(QStringLiteral("Checking the moves: %1 of %2")
        .arg(review_.checkedPositions()).arg(review_.moves().size() + 1));
    reviewWidget_->setVisible(!review_.isEmpty());
    graph_->setReview(review_);
    whitePractice_->setVisible(!running && !Practice::mistakes(review_, tempo::core::Color::White).empty());
    blackPractice_->setVisible(!running && !Practice::mistakes(review_, tempo::core::Color::Black).empty());
    whiteSummary_->setText(playerSummary(tempo::core::Color::White));
    blackSummary_->setText(playerSummary(tempo::core::Color::Black));
}

QString MoveListPanel::playerSummary(tempo::core::Color color) const {
    const PlayerReview player = review_.player(color);
    QStringList parts;
    if (player.accuracy.has_value()) {
        parts.push_back(QStringLiteral("%1% accuracy").arg(qRound(*player.accuracy)));
    }
    const auto addCount = [&](int number, const QString& one, const QString& many, MoveVerdict verdict) {
        if (number > 0) {
            parts.push_back(QStringLiteral("<span style='color:%1'>%2 %3</span>")
                .arg(verdictColor(verdict).name()).arg(number).arg(number == 1 ? one : many));
        }
    };
    addCount(player.inaccuracies, "inaccuracy", "inaccuracies", MoveVerdict::Inaccuracy);
    addCount(player.mistakes, "mistake", "mistakes", MoveVerdict::Mistake);
    addCount(player.blunders, "blunder", "blunders", MoveVerdict::Blunder);
    return QStringLiteral("<b>%1</b>&nbsp;&nbsp;%2")
        .arg(color == tempo::core::Color::White ? QStringLiteral("White") : QStringLiteral("Black"),
             parts.join(QStringLiteral("  \u00b7  ")));
}

void MoveListPanel::setCurrentPly(int ply) {
    const QSignalBlocker blocker(table_);
    graph_->setCurrentPly(ply);
    const int column = (ply - 1) % 2;
    const auto row = std::find_if(rows_.begin(), rows_.end(), [&](const Row& candidate) {
        return !candidate.note && (candidate.ply == ply || candidate.ply + 1 == ply);
    });
    if (ply <= 0 || ply > static_cast<int>(sans_.size()) || row == rows_.end()) {
        table_->setCurrentCell(-1, -1);
        return;
    }
    QTableWidgetItem* item = table_->item(static_cast<int>(row - rows_.begin()), column);
    if (item != table_->currentItem()) {
        table_->setCurrentItem(item);
        table_->scrollToItem(item, QAbstractItemView::PositionAtCenter);
    }
}

void MoveListPanel::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);
    // The colours of the marks belong to the theme.
    if (event->type() == QEvent::PaletteChange && !review_.isEmpty()) {
        updateRows();
        whiteSummary_->setText(playerSummary(tempo::core::Color::White));
        blackSummary_->setText(playerSummary(tempo::core::Color::Black));
    }
}

void MoveListPanel::updateEmptyState(bool empty) {
    emptyLabel_->setVisible(empty);
    emptyActionButton_->setVisible(empty);
    table_->setVisible(!empty);
}

}  // namespace tempo::gui
