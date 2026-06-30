#include "gui/panels/engine_output_panel.hpp"

#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QVBoxLayout>

namespace tempo::gui {

EngineOutputPanel::EngineOutputPanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(8);

    placeholderLabel_ = new QLabel("No engine output yet.", this);
    placeholderLabel_->setProperty("tempoRole", "secondary");
    placeholderLabel_->setWordWrap(true);
    layout->addWidget(placeholderLabel_);

    table_ = new QTableWidget(this);
    table_->setColumnCount(8);
    table_->setHorizontalHeaderLabels({"Engine", "PV#", "Depth", "Score", "Nodes", "NPS", "Hash", "PV"});
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(6, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(7, QHeaderView::Stretch);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionMode(QAbstractItemView::NoSelection);
    table_->setAlternatingRowColors(true);
    layout->addWidget(table_);

    updatePlaceholderVisibility();
}

void EngineOutputPanel::clearLines() {
    table_->setRowCount(0);
    setStatusMessage("No engine output yet.");
}

void EngineOutputPanel::setStatusMessage(const QString& message) {
    placeholderLabel_->setText(message);
    updatePlaceholderVisibility();
}

void EngineOutputPanel::updateLine(const tempo::gui::EngineOutputLine& line) {
    const int row = rowForLine(line.source, line.multiPv);
    const QStringList values = {
        line.source,
        QString::number(line.multiPv),
        line.depth,
        line.score,
        line.nodes,
        line.nps,
        line.hashfull,
        line.pvSan
    };

    for (int column = 0; column < values.size(); ++column) {
        QTableWidgetItem* item = table_->item(row, column);
        if (item == nullptr) {
            item = new QTableWidgetItem;
            table_->setItem(row, column, item);
        }
        item->setText(values[column]);
    }
    updatePlaceholderVisibility();
}

int EngineOutputPanel::rowForLine(const QString& source, int multiPv) {
    for (int row = 0; row < table_->rowCount(); ++row) {
        const auto* sourceItem = table_->item(row, 0);
        const auto* pvItem = table_->item(row, 1);
        if (sourceItem != nullptr && pvItem != nullptr &&
            sourceItem->text() == source &&
            pvItem->text().toInt() == multiPv) {
            return row;
        }
    }

    const int row = table_->rowCount();
    table_->insertRow(row);
    return row;
}

void EngineOutputPanel::updatePlaceholderVisibility() {
    const bool empty = table_->rowCount() == 0;
    placeholderLabel_->setVisible(empty);
    table_->setVisible(!empty);
}

}  // namespace tempo::gui
