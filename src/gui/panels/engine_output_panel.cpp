#include "gui/panels/engine_output_panel.hpp"

#include <QAbstractItemView>
#include <QComboBox>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

namespace tempo::gui {
namespace {

enum Column {
    kEngineColumn,
    kScoreColumn,
    kDepthColumn,
    kLineColumn,
    kColumnCount
};

constexpr int kVariationRole = Qt::UserRole;

}  // namespace

QString compactNumber(quint64 value) {
    if (value < 1000) {
        return QString::number(value);
    }
    if (value < 1000000) {
        return QStringLiteral("%1k").arg(static_cast<double>(value) / 1e3, 0, 'f', value < 10000 ? 1 : 0);
    }
    if (value < 1000000000) {
        return QStringLiteral("%1M").arg(static_cast<double>(value) / 1e6, 0, 'f', 1);
    }
    return QStringLiteral("%1G").arg(static_cast<double>(value) / 1e9, 0, 'f', 1);
}

EngineOutputPanel::EngineOutputPanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 8, 10, 10);
    layout->setSpacing(8);

    choices_ = new QWidget(this);
    auto* choicesLayout = new QHBoxLayout(choices_);
    choicesLayout->setContentsMargins(0, 0, 0, 0);
    choicesLayout->setSpacing(8);
    engineBox_ = new QComboBox(choices_);
    engineBox_->setAccessibleName(QStringLiteral("Analysis engine"));
    linesSpin_ = new QSpinBox(choices_);
    linesSpin_->setRange(1, 5);
    linesSpin_->setAccessibleName(QStringLiteral("Number of lines"));
    choicesLayout->addWidget(engineBox_, 1);
    choicesLayout->addWidget(new QLabel("Lines", choices_));
    choicesLayout->addWidget(linesSpin_);
    layout->addWidget(choices_);
    const auto report = [this]() { emit analysisChanged(engineBox_->currentIndex(), linesSpin_->value()); };
    connect(engineBox_, &QComboBox::activated, this, report);
    connect(linesSpin_, &QSpinBox::valueChanged, this, report);
    choices_->hide();

    searchLabel_ = new QLabel(this);
    searchLabel_->setProperty("tempoRole", "secondary");
    searchLabel_->setToolTip(QStringLiteral("Scores are from White's side: + is good for White."));
    layout->addWidget(searchLabel_);

    placeholderLabel_ = new QLabel(this);
    placeholderLabel_->setProperty("tempoRole", "secondary");
    placeholderLabel_->setWordWrap(true);
    layout->addWidget(placeholderLabel_);

    table_ = new QTableWidget(this);
    table_->setColumnCount(kColumnCount);
    table_->setHorizontalHeaderLabels({"Engine", "Score", "Depth", "Best line"});
    table_->horizontalHeader()->setSectionResizeMode(kEngineColumn, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(kScoreColumn, QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(kDepthColumn, QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(kLineColumn, QHeaderView::Stretch);
    table_->horizontalHeaderItem(kLineColumn)->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table_->setColumnWidth(kScoreColumn, 66);
    table_->setColumnWidth(kDepthColumn, 56);
    table_->verticalHeader()->setVisible(false);
    table_->verticalHeader()->setDefaultSectionSize(28);
    table_->setWordWrap(false);
    table_->setTextElideMode(Qt::ElideRight);
    table_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionMode(QAbstractItemView::NoSelection);
    table_->setFocusPolicy(Qt::NoFocus);
    table_->setAccessibleName(QStringLiteral("Engine output"));
    layout->addWidget(table_, 1);

    actionButton_ = new QPushButton(this);
    connect(actionButton_, &QPushButton::clicked, this, &EngineOutputPanel::actionRequested);
    layout->addWidget(actionButton_, 0, Qt::AlignLeft);
    layout->addStretch(0);

    setMinimumHeight(120);
    clearLines();
    setActionButton({});
}

void EngineOutputPanel::clearLines() {
    table_->setRowCount(0);
    searchLabel_->clear();
    updatePlaceholderVisibility();
}

void EngineOutputPanel::showAnalysisChoices(const QStringList& engines, int engine, int lines) {
    const QSignalBlocker blocker(linesSpin_);
    engineBox_->clear();
    engineBox_->addItems(engines);
    engineBox_->setCurrentIndex(engine);
    linesSpin_->setValue(lines);
    choices_->show();
}

void EngineOutputPanel::hideAnalysisChoices() {
    choices_->hide();
}

void EngineOutputPanel::setStatusMessage(const QString& message) {
    placeholderLabel_->setText(message);
}

void EngineOutputPanel::setActionButton(const QString& text) {
    actionButton_->setVisible(!text.isEmpty());
    actionButton_->setText(text);
}

void EngineOutputPanel::updateLine(const tempo::gui::EngineOutputLine& line) {
    const int row = rowForLine(line.source, line.multiPv);
    const auto setText = [&](int column, const QString& text, Qt::Alignment alignment) {
        QTableWidgetItem* item = table_->item(row, column);
        if (item == nullptr) {
            item = new QTableWidgetItem;
            item->setTextAlignment(alignment);
            if (column == kScoreColumn) {
                QFont font = table_->font();
                font.setBold(true);
                item->setFont(font);
            }
            table_->setItem(row, column, item);
        }
        item->setText(text);
        item->setToolTip(text);
    };
    setText(kEngineColumn, line.source, Qt::AlignLeft | Qt::AlignVCenter);
    setText(kScoreColumn, line.score, Qt::AlignCenter);
    setText(kDepthColumn, line.depth, Qt::AlignCenter);
    setText(kLineColumn, line.pvSan, Qt::AlignLeft | Qt::AlignVCenter);
    table_->item(row, kEngineColumn)->setData(kVariationRole, line.multiPv);

    QStringList parts{line.source};
    if (line.nodes.has_value()) {
        parts.push_back(QStringLiteral("%1 nodes").arg(compactNumber(*line.nodes)));
    }
    if (line.nps.has_value()) {
        parts.push_back(QStringLiteral("%1 per second").arg(compactNumber(*line.nps)));
    }
    if (line.hashfull.has_value()) {
        parts.push_back(QStringLiteral("hash %1%").arg(*line.hashfull / 10));
    }
    searchLabel_->setText(parts.join(QStringLiteral("  \u00b7  ")));
    updateEngineColumn();
    updatePlaceholderVisibility();
}

int EngineOutputPanel::rowForLine(const QString& source, int multiPv) {
    for (int row = 0; row < table_->rowCount(); ++row) {
        const QTableWidgetItem* item = table_->item(row, kEngineColumn);
        if (item != nullptr && item->text() == source && item->data(kVariationRole).toInt() == multiPv) {
            return row;
        }
    }

    const int row = table_->rowCount();
    table_->insertRow(row);
    return row;
}

void EngineOutputPanel::updateEngineColumn() {
    // With one engine its name stands above the lines already.
    bool several = false;
    for (int row = 1; row < table_->rowCount(); ++row) {
        const QTableWidgetItem* first = table_->item(0, kEngineColumn);
        const QTableWidgetItem* item = table_->item(row, kEngineColumn);
        several = several || (first != nullptr && item != nullptr && first->text() != item->text());
    }
    table_->setColumnHidden(kEngineColumn, !several);
}

void EngineOutputPanel::updatePlaceholderVisibility() {
    const bool empty = table_->rowCount() == 0;
    placeholderLabel_->setVisible(empty);
    searchLabel_->setVisible(!empty);
    table_->setVisible(!empty);
}

}  // namespace tempo::gui
