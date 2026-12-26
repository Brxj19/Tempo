#include "gui/panels/move_list_panel.hpp"

#include <QAction>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QToolButton>
#include <QVBoxLayout>

namespace tempo::gui {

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
    layout->addWidget(table_, 1);
    layout->addStretch(0);
    navigationLayout_ = new QHBoxLayout;
    navigationLayout_->setSpacing(4);
    layout->addLayout(navigationLayout_);

    connect(table_, &QTableWidget::currentCellChanged, this, [this](int row, int column, int, int) {
        if (row < 0 || column < 0 || table_->item(row, column) == nullptr) {
            return;
        }
        emit plySelected(row * 2 + column + 1);
    });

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
    const QSignalBlocker blocker(table_);
    const int rows = static_cast<int>((moves.size() + 1U) / 2U);
    const int oldRows = table_->rowCount();
    table_->setRowCount(rows);
    for (int row = oldRows; row < rows; ++row) {
        table_->setVerticalHeaderItem(row, new QTableWidgetItem(QString::number(row + 1)));
    }

    // Only cells that differ are touched, so a long game stays quick.
    for (std::size_t index = 0; index < moves.size(); ++index) {
        const int row = static_cast<int>(index / 2U);
        const int column = static_cast<int>(index % 2U);
        const QString san = QString::fromStdString(moves[index].san);
        if (QTableWidgetItem* item = table_->item(row, column); item == nullptr) {
            table_->setItem(row, column, new QTableWidgetItem(san));
        } else if (item->text() != san) {
            item->setText(san);
        }
    }
    if (moves.size() % 2U == 1U) {
        delete table_->takeItem(rows - 1, 1);
    }

    updateEmptyState(moves.empty());
}

void MoveListPanel::setCurrentPly(int ply) {
    const QSignalBlocker blocker(table_);
    const int row = (ply - 1) / 2;
    const int column = (ply - 1) % 2;
    if (ply <= 0 || table_->item(row, column) == nullptr) {
        table_->setCurrentCell(-1, -1);
        return;
    }
    table_->setCurrentCell(row, column);
    table_->scrollToItem(table_->item(row, column), QAbstractItemView::PositionAtCenter);
}

void MoveListPanel::updateEmptyState(bool empty) {
    emptyLabel_->setVisible(empty);
    emptyActionButton_->setVisible(empty);
    table_->setVisible(!empty);
}

}  // namespace tempo::gui
