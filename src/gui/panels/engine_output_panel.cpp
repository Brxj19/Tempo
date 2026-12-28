#include "gui/panels/engine_output_panel.hpp"

#include <QComboBox>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

#include "gui/analysis_text.hpp"
#include "gui/chess_text.hpp"
#include "gui/panels/engine_lines.hpp"
#include "gui/toggle_switch.hpp"

namespace tempo::gui {
namespace {

constexpr int kThinkingDelayMs = 250;

}  // namespace

EngineOutputPanel::EngineOutputPanel(QWidget* parent) : QFrame(parent) {
    setProperty("tempoRole", "card");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 10, 12, 10);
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
    auto* names = new QVBoxLayout;
    names->setSpacing(1);
    engineLabel_ = new QLabel(header_);
    engineLabel_->setProperty("tempoRole", "heading");
    depthLabel_ = new QLabel(header_);
    depthLabel_->setProperty("tempoRole", "muted");
    for (QLabel* label : {engineLabel_, depthLabel_}) {
        label->setTextFormat(Qt::PlainText);
        // A long engine name must not push the buttons out of the panel.
        label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        names->addWidget(label);
    }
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
        QStringLiteral("Options"), QStringLiteral("Choose the engine and the number of lines"));
    headerLayout->addWidget(switch_);
    headerLayout->addLayout(names, 1);
    headerLayout->addWidget(threatButton_);
    headerLayout->addWidget(detailsButton_);
    headerLayout->addWidget(scoreLabel_);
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
    bestMoveLabel_ = new ChessLabel(summary_);
    bestMoveLabel_->setAccessibleName(QStringLiteral("Who is better and what to play"));
    bestMoveLabel_->setWordWrap(true);
    summaryLayout->addWidget(bestMoveLabel_);
    layout->addWidget(summary_);
    hintLabel_ = new QLabel(this);
    hintLabel_->setProperty("tempoRole", "muted");
    hintLabel_->setWordWrap(true);
    layout->addWidget(hintLabel_);
    thinkingTimer_.setSingleShot(true);
    thinkingTimer_.setInterval(kThinkingDelayMs);
    connect(&thinkingTimer_, &QTimer::timeout, this, [this]() {
        bestMoveLabel_->setText(QStringLiteral("Thinking..."));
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

    placeholderLabel_ = new ChessLabel(this);
    placeholderLabel_->setProperty("tempoRole", "secondary");
    placeholderLabel_->setWordWrap(true);
    layout->addWidget(placeholderLabel_);

    lines_ = new EngineLines(this);
    layout->addWidget(lines_);

    actionButton_ = new QPushButton(this);
    connect(actionButton_, &QPushButton::clicked, this, &EngineOutputPanel::actionRequested);
    layout->addWidget(actionButton_, 0, Qt::AlignLeft);

    QFont scoreFont = font();
    scoreFont.setPointSizeF(scoreFont.pointSizeF() * 1.8);
    scoreFont.setBold(true);
    scoreLabel_->setFont(scoreFont);
    scoreLabel_->setToolTip(QStringLiteral("In pawns, from White's side: + is good for White, - is good for Black."));

    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    clearLines();
    setActionButton({});
}

void EngineOutputPanel::clearLines() {
    lines_->clear();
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
    depthLabel_->clear();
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
        depthLabel_->clear();
        bestMoveLabel_->setText(ending);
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
        bestMoveLabel_->setText(QStringLiteral("If it were %1's turn, %1 would play %2.").arg(side, move));
    } else {
        scoreLabel_->setText(shortScore(*line.whiteScore));
        bestMoveLabel_->setText(
            QStringLiteral("%1 Best move for %2: %3").arg(verdictText(*line.whiteScore), side, move));
    }
    engineLabel_->setText(line.source);
    depthLabel_->setText(searchDetails(line));
}

void EngineOutputPanel::updateLine(const tempo::gui::EngineOutputLine& line) {
    if (analysing_) {
        updateSummary(line);
    }
    lines_->setNamesShown(!analysing_);
    lines_->setLine(line, analysing_ ? std::optional<tempo::core::Board>(analysedBoard_) : std::nullopt);
    updateVisibility();
}

void EngineOutputPanel::updateVisibility() {
    const bool details = analysing_ && detailsButton_->isChecked();
    const bool lines = lines_->count() > 0;
    switch_->setChecked(analysing_);
    header_->setVisible(analysing_ || analysisAvailable_);
    scoreLabel_->setVisible(analysing_ && !scoreLabel_->text().isEmpty());
    if (!analysing_) {
        engineLabel_->setText(QStringLiteral("Analysis"));
        depthLabel_->clear();
    }
    depthLabel_->setVisible(!depthLabel_->text().isEmpty());
    threatButton_->setVisible(analysing_);
    detailsButton_->setVisible(analysing_);
    summary_->setVisible(analysing_);
    choices_->setVisible(details);
    hintLabel_->setVisible(analysing_ && !hintLabel_->text().isEmpty());
    placeholderLabel_->setVisible(!analysing_ && !lines);
    lines_->setVisible(lines);
}

}  // namespace tempo::gui
