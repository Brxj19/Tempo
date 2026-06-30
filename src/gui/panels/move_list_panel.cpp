#include "gui/panels/move_list_panel.hpp"

#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace tempo::gui {

MoveListPanel::MoveListPanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(8);

    emptyLabel_ = new QLabel("No moves yet. Start a new game or make the first move on the board.", this);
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
    table_->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table_->setSelectionBehavior(QAbstractItemView::SelectItems);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setAlternatingRowColors(true);
    table_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    table_->setAccessibleName(QStringLiteral("Move list"));
    table_->setAccessibleDescription(QStringLiteral("Use the arrow keys to review moves and press Enter to jump the board to the selected ply."));
    layout->addWidget(table_);

    connect(table_, &QTableWidget::cellClicked, this, [this](int row, int column) {
        const int ply = row * 2 + column + 1;
        emit plySelected(ply);
    });
    connect(table_, &QTableWidget::currentCellChanged, this, [this](int row, int column, int, int) {
        if (syncingSelection_ || row < 0 || column < 0 || table_->item(row, column) == nullptr) {
            return;
        }
        emit plySelected(row * 2 + column + 1);
    });

    updateEmptyState(true);
}

void MoveListPanel::setMoves(const std::vector<tempo::match::MoveRecord>& moves) {
    const int rows = static_cast<int>((moves.size() + 1U) / 2U);
    table_->clearContents();
    table_->setRowCount(rows);

    for (int row = 0; row < rows; ++row) {
        table_->setVerticalHeaderItem(row, new QTableWidgetItem(QString::number(row + 1)));
    }

    for (std::size_t index = 0; index < moves.size(); ++index) {
        const int row = static_cast<int>(index / 2U);
        const int column = static_cast<int>(index % 2U);
        table_->setItem(row, column, new QTableWidgetItem(QString::fromStdString(moves[index].san)));
    }

    updateEmptyState(moves.empty());
}

void MoveListPanel::setCurrentPly(int ply) {
    syncingSelection_ = true;
    table_->clearSelection();
    if (ply <= 0) {
        syncingSelection_ = false;
        return;
    }

    const int row = (ply - 1) / 2;
    const int column = (ply - 1) % 2;
    if (table_->item(row, column) != nullptr) {
        table_->setCurrentCell(row, column);
        table_->scrollToItem(table_->item(row, column), QAbstractItemView::PositionAtCenter);
    }
    syncingSelection_ = false;
}

void MoveListPanel::updateEmptyState(bool empty) {
    emptyLabel_->setVisible(empty);
    emptyActionButton_->setVisible(empty);
    table_->setVisible(!empty);
}

}  // namespace tempo::gui
