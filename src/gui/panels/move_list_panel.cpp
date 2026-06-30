#include "gui/panels/move_list_panel.hpp"

#include <QHeaderView>
#include <QTableWidget>
#include <QVBoxLayout>

namespace tempo::gui {

MoveListPanel::MoveListPanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);

    table_ = new QTableWidget(this);
    table_->setColumnCount(2);
    table_->setHorizontalHeaderLabels({"White", "Black"});
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table_->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table_->setSelectionBehavior(QAbstractItemView::SelectItems);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setAlternatingRowColors(true);
    layout->addWidget(table_);

    connect(table_, &QTableWidget::cellClicked, this, [this](int row, int column) {
        const int ply = row * 2 + column + 1;
        emit plySelected(ply);
    });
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
}

void MoveListPanel::setCurrentPly(int ply) {
    table_->clearSelection();
    if (ply <= 0) {
        return;
    }

    const int row = (ply - 1) / 2;
    const int column = (ply - 1) % 2;
    if (table_->item(row, column) != nullptr) {
        table_->setCurrentCell(row, column);
    }
}

}  // namespace tempo::gui
