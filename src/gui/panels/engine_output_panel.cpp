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
#include <QToolButton>
#include <QVBoxLayout>

#include "gui/analysis_text.hpp"
#include "gui/toggle_switch.hpp"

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
constexpr int kThinkingDelayMs = 250;
constexpr std::size_t kShownMoves = 8;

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

    header_ = new QWidget(this);
    auto* headerLayout = new QHBoxLayout(header_);
    headerLayout->setContentsMargins(0, 0, 0, 0);
    headerLayout->setSpacing(10);
    switch_ = new ToggleSwitch(header_);
    switch_->setText(QStringLiteral("Analysis"));
    switch_->setAccessibleName(QStringLiteral("Analysis"));
    switch_->setToolTip(QStringLiteral("Turn the engine's analysis on or off"));
    scoreLabel_ = new QLabel(header_);
    scoreLabel_->setAccessibleName(QStringLiteral("Score"));
    engineLabel_ = new QLabel(header_);
    engineLabel_->setProperty("tempoRole", "muted");
    // A long engine name must not push the buttons out of the panel.
    engineLabel_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    const auto makeButton = [this](const QString& text, const QString& toolTip) {
        auto* button = new QToolButton(header_);
        button->setText(text);
        button->setToolTip(toolTip);
        button->setCheckable(true);
        return button;
    };
    threatButton_ = makeButton(
        QStringLiteral("Threat"), QStringLiteral("Show what the other side would do if it could move now"));
    detailsButton_ = makeButton(
        QStringLiteral("Details"), QStringLiteral("Show the engine, all lines, the depth and the speed"));
    headerLayout->addWidget(switch_);
    headerLayout->addWidget(scoreLabel_);
    headerLayout->addWidget(engineLabel_, 1);
    headerLayout->addWidget(threatButton_);
    headerLayout->addWidget(detailsButton_);
    layout->addWidget(header_);
    connect(switch_, &ToggleSwitch::clicked, this, &EngineOutputPanel::analysisToggled);
    connect(threatButton_, &QToolButton::clicked, this, &EngineOutputPanel::threatToggled);
    connect(detailsButton_, &QToolButton::clicked, this, [this](bool on) {
        updateVisibility();
        emit detailsToggled(on);
    });

    summary_ = new QWidget(this);
    auto* summaryLayout = new QVBoxLayout(summary_);
    summaryLayout->setContentsMargins(0, 2, 0, 2);
    summaryLayout->setSpacing(4);
    verdictLabel_ = new QLabel(summary_);
    verdictLabel_->setAccessibleName(QStringLiteral("Who is better"));
    bestMoveLabel_ = new QLabel(summary_);
    bestMoveLabel_->setAccessibleName(QStringLiteral("Best move"));
    lineLabel_ = new QLabel(summary_);
    lineLabel_->setAccessibleName(QStringLiteral("Best line"));
    lineLabel_->setProperty("tempoRole", "secondary");
    for (QLabel* label : {verdictLabel_, bestMoveLabel_, lineLabel_}) {
        label->setTextFormat(Qt::PlainText);
        label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        summaryLayout->addWidget(label);
    }
    layout->addWidget(summary_);
    hintLabel_ = new QLabel(this);
    hintLabel_->setProperty("tempoRole", "muted");
    hintLabel_->setWordWrap(true);
    layout->addWidget(hintLabel_);
    thinkingTimer_.setSingleShot(true);
    thinkingTimer_.setInterval(kThinkingDelayMs);
    connect(&thinkingTimer_, &QTimer::timeout, this, [this]() {
        verdictLabel_->setText(QStringLiteral("Thinking..."));
        bestMoveLabel_->clear();
        lineLabel_->clear();
    });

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

    QFont scoreFont = font();
    scoreFont.setPointSizeF(scoreFont.pointSizeF() * 1.8);
    scoreFont.setBold(true);
    scoreLabel_->setFont(scoreFont);
    QFont verdictFont = font();
    verdictFont.setPointSizeF(verdictFont.pointSizeF() * 1.15);
    verdictFont.setBold(true);
    verdictLabel_->setFont(verdictFont);
    scoreLabel_->setToolTip(QStringLiteral("In pawns, from White's side: + is good for White, - is good for Black."));

    setMinimumHeight(120);
    clearLines();
    setActionButton({});
}

void EngineOutputPanel::clearLines() {
    table_->setRowCount(0);
    searchLabel_->clear();
    updateVisibility();
}

void EngineOutputPanel::setAnalysisAvailable(bool available) {
    analysisAvailable_ = available;
    updateVisibility();
}

void EngineOutputPanel::beginAnalysis(const QStringList& engines, int engine, int lines) {
    const QSignalBlocker blocker(linesSpin_);
    engineBox_->clear();
    engineBox_->addItems(engines);
    engineBox_->setCurrentIndex(engine);
    linesSpin_->setValue(lines);
    analysing_ = true;
    scoreLabel_->clear();
    engineLabel_->clear();
    clearLines();
}

void EngineOutputPanel::endAnalysis() {
    analysing_ = false;
    thinkingTimer_.stop();
    clearLines();
}

void EngineOutputPanel::setAnalysedPosition(const tempo::core::Board& board, bool threat) {
    analysedBoard_ = board;
    threat_ = threat;
    threatButton_->setChecked(threat);
    clearLines();

    const QString ending = finishedText(board);
    if (!ending.isEmpty()) {
        thinkingTimer_.stop();
        scoreLabel_->clear();
        engineLabel_->clear();
        verdictLabel_->setText(ending);
        bestMoveLabel_->clear();
        lineLabel_->clear();
        updateVisibility();
    } else {
        thinkingTimer_.start();
    }
}

void EngineOutputPanel::setThreatAvailable(bool available) {
    threatButton_->setEnabled(available);
}

void EngineOutputPanel::setSeveralLinesPossible(bool possible) {
    linesSpin_->setEnabled(possible);
    linesSpin_->setToolTip(possible ? QString() : QStringLiteral("This engine can only show its best line."));
}

void EngineOutputPanel::setDetailsVisible(bool visible) {
    detailsButton_->setChecked(visible);
    updateVisibility();
}

void EngineOutputPanel::setStatusMessage(const QString& message) {
    placeholderLabel_->setText(message);
}

void EngineOutputPanel::setActionButton(const QString& text) {
    actionButton_->setVisible(!text.isEmpty());
    actionButton_->setText(text);
}

void EngineOutputPanel::setHint(const QString& hint) {
    hintLabel_->setText(hint);
    updateVisibility();
}

void EngineOutputPanel::updateSummary(const tempo::gui::EngineOutputLine& line) {
    if (line.multiPv != 1 || !line.whiteScore.has_value() || line.pv.empty()) {
        return;
    }
    thinkingTimer_.stop();
    const QString side = analysedBoard_.sideToMove() == tempo::core::Color::White
        ? QStringLiteral("White")
        : QStringLiteral("Black");
    const QString move = numberedLine(analysedBoard_, line.pv, 1).section(' ', 1);
    if (threat_) {
        // The score of the real position stays: this one is about a move that nobody can play now.
        verdictLabel_->setText(QStringLiteral("If it were %1's turn:").arg(side));
        bestMoveLabel_->setText(QStringLiteral("%1 would play %2").arg(side, move));
    } else {
        scoreLabel_->setText(shortScore(*line.whiteScore));
        verdictLabel_->setText(verdictText(*line.whiteScore));
        bestMoveLabel_->setText(QStringLiteral("Best move for %1: %2").arg(side, move));
    }
    engineLabel_->setText(QStringLiteral("%1\nDepth %2").arg(line.source, line.depth));
    lineLabel_->setText(numberedLine(analysedBoard_, line.pv, kShownMoves));
}

void EngineOutputPanel::updateLine(const tempo::gui::EngineOutputLine& line) {
    if (analysing_) {
        updateSummary(line);
    }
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
    updateVisibility();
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

void EngineOutputPanel::updateVisibility() {
    const bool details = analysing_ && detailsButton_->isChecked();
    const bool lines = table_->rowCount() > 0 && (!analysing_ || details);
    switch_->setChecked(analysing_);
    header_->setVisible(analysing_ || analysisAvailable_);
    scoreLabel_->setVisible(analysing_ && !scoreLabel_->text().isEmpty());
    if (!analysing_) {
        engineLabel_->setText(QStringLiteral("Analysis"));
    }
    threatButton_->setVisible(analysing_);
    detailsButton_->setVisible(analysing_);
    summary_->setVisible(analysing_);
    // The table has the same moves and more.
    lineLabel_->setVisible(!lines);
    choices_->setVisible(details);
    hintLabel_->setVisible(analysing_ && !details && !hintLabel_->text().isEmpty());
    placeholderLabel_->setVisible(!analysing_ && !lines);
    searchLabel_->setVisible(lines);
    table_->setVisible(lines);
}

}  // namespace tempo::gui
