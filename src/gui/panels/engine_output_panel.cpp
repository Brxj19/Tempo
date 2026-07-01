#include "gui/panels/engine_output_panel.hpp"

#include <algorithm>

#include <QAbstractItemView>
#include <QHeaderView>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QHBoxLayout>
#include <QTableWidget>
#include <QVBoxLayout>

namespace tempo::gui {

EngineOutputPanel::EngineOutputPanel(QWidget* parent) : QWidget(parent) {
    auto* rootLayout = new QHBoxLayout(this);
    rootLayout->setContentsMargins(12, 12, 12, 12);
    rootLayout->setSpacing(12);

    auto* evalColumn = new QVBoxLayout;
    evalColumn->setContentsMargins(0, 0, 0, 0);
    evalColumn->setSpacing(6);
    evalLabel_ = new QLabel("0.00", this);
    evalLabel_->setAlignment(Qt::AlignCenter);
    evalLabel_->setProperty("tempoRole", "secondary");
    evalBar_ = new QProgressBar(this);
    evalBar_->setOrientation(Qt::Vertical);
    evalBar_->setTextVisible(false);
    evalBar_->setRange(0, 1000);
    evalBar_->setValue(500);
    evalBar_->setFixedWidth(18);
    evalBar_->setFixedHeight(180);
    evalColumn->addWidget(evalLabel_);
    evalColumn->addWidget(evalBar_, 1, Qt::AlignHCenter);
    evalColumn->addStretch(1);
    rootLayout->addLayout(evalColumn);

    auto* layout = new QVBoxLayout;
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    rootLayout->addLayout(layout, 1);

    placeholderLabel_ = new QLabel("No engine output yet.", this);
    placeholderLabel_->setProperty("tempoRole", "secondary");
    placeholderLabel_->setWordWrap(true);
    layout->addWidget(placeholderLabel_);

    busyIndicator_ = new QProgressBar(this);
    busyIndicator_->setRange(0, 0);
    busyIndicator_->setTextVisible(false);
    busyIndicator_->setVisible(false);
    layout->addWidget(busyIndicator_);

    actionButton_ = new QPushButton(this);
    actionButton_->setVisible(false);
    connect(actionButton_, &QPushButton::clicked, this, &EngineOutputPanel::actionRequested);
    layout->addWidget(actionButton_, 0, Qt::AlignLeft);

    table_ = new QTableWidget(this);
    table_->setColumnCount(8);
    table_->setHorizontalHeaderLabels({"Engine", "PV#", "Depth", "Score", "Nodes", "NPS", "Hash", "PV"});
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Interactive);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(7, QHeaderView::Stretch);
    table_->setColumnWidth(0, 150);
    table_->setColumnWidth(1, 44);
    table_->setColumnWidth(2, 58);
    table_->setColumnWidth(3, 72);
    table_->setColumnWidth(4, 92);
    table_->setColumnWidth(5, 92);
    table_->setColumnWidth(6, 62);
    table_->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    table_->verticalHeader()->setDefaultSectionSize(28);
    table_->setWordWrap(false);
    table_->setTextElideMode(Qt::ElideRight);
    table_->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    table_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionMode(QAbstractItemView::NoSelection);
    table_->setAlternatingRowColors(true);
    table_->setAccessibleName(QStringLiteral("Engine output"));
    layout->addWidget(table_);

    setEvalBarVisible(false);
    updatePlaceholderVisibility();
}

void EngineOutputPanel::clearLines() {
    table_->setRowCount(0);
    busy_ = false;
    busyIndicator_->setVisible(false);
    clearEvaluation();
    setStatusMessage("No engine output yet.");
}

void EngineOutputPanel::setStatusMessage(const QString& message) {
    placeholderLabel_->setText(message);
    updatePlaceholderVisibility();
}

void EngineOutputPanel::setBusy(bool busy, const QString& message) {
    busy_ = busy;
    if (!message.isEmpty()) {
        placeholderLabel_->setText(message);
    }
    busyIndicator_->setVisible(busy_);
    updatePlaceholderVisibility();
}

void EngineOutputPanel::setActionButton(const QString& text) {
    actionButton_->setVisible(!text.isEmpty());
    actionButton_->setText(text);
}

void EngineOutputPanel::setEvalBarVisible(bool visible) {
    evalBar_->setVisible(visible);
    evalLabel_->setVisible(visible);
}

void EngineOutputPanel::setEvaluation(const QString& score, tempo::core::Color sideToMove) {
    const double normalized = normalizedEvaluation(score, sideToMove);
    evalBar_->setValue(static_cast<int>((normalized + 1.0) * 500.0));
    evalLabel_->setText(score);
}

void EngineOutputPanel::clearEvaluation() {
    evalBar_->setValue(500);
    evalLabel_->setText("0.00");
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

    table_->setUpdatesEnabled(false);
    for (int column = 0; column < values.size(); ++column) {
        QTableWidgetItem* item = table_->item(row, column);
        if (item == nullptr) {
            item = new QTableWidgetItem;
            table_->setItem(row, column, item);
        }
        if (item->text() != values[column]) {
            item->setText(values[column]);
            item->setToolTip(values[column]);
        }
    }
    table_->setUpdatesEnabled(true);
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

double EngineOutputPanel::normalizedEvaluation(const QString& score, tempo::core::Color sideToMove) {
    if (score.isEmpty() || score == "--") {
        return 0.0;
    }

    double normalized = 0.0;
    if (score.startsWith('#')) {
        bool ok = false;
        const int mate = score.sliced(1).toInt(&ok);
        if (!ok) {
            return 0.0;
        }
        normalized = mate > 0 ? 1.0 : -1.0;
    } else {
        bool ok = false;
        const double pawns = score.toDouble(&ok);
        if (!ok) {
            return 0.0;
        }
        normalized = std::clamp(pawns / 6.0, -1.0, 1.0);
    }

    return sideToMove == tempo::core::Color::White ? normalized : -normalized;
}

void EngineOutputPanel::updatePlaceholderVisibility() {
    const bool empty = table_->rowCount() == 0;
    placeholderLabel_->setVisible(empty);
    busyIndicator_->setVisible(empty && busy_);
    actionButton_->setVisible(empty && !actionButton_->text().isEmpty());
    table_->setVisible(!empty);
}

}  // namespace tempo::gui
