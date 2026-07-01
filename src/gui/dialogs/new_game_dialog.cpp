#include "gui/dialogs/new_game_dialog.hpp"

#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include "core/variant.hpp"
#include "gui/dialogs/dialog_chrome.hpp"

namespace tempo::gui {

NewGameDialog::NewGameDialog(
    const GuiPreferences& preferences,
    const std::vector<tempo::engine::EngineDefinition>& engines,
    QWidget* parent)
    : QDialog(parent),
      engines_(engines) {
    setWindowTitle("New Game");
    setAccessibleName(QStringLiteral("New game dialog"));

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(12);
    layout->addWidget(createDialogHeader(
        "New Game",
        "Configure the players, starting position, and time control for a hotseat or engine game.",
        this));

    auto* content = new QWidget(this);
    auto* contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(12);

    whitePlayerBox_ = new QComboBox(this);
    whitePlayerBox_->addItems({"Human", "Engine"});
    blackPlayerBox_ = new QComboBox(this);
    blackPlayerBox_->addItems({"Human", "Engine"});
    whiteNameEdit_ = new QLineEdit("White", this);
    blackNameEdit_ = new QLineEdit("Black", this);
    whiteEngineBox_ = new QComboBox(this);
    blackEngineBox_ = new QComboBox(this);
    for (const auto& engine : engines_) {
        const QString name = QString::fromStdString(engine.name.empty() ? engine.detectedName : engine.name);
        whiteEngineBox_->addItem(name);
        blackEngineBox_->addItem(name);
    }

    variantBox_ = new QComboBox(this);
    variantBox_->addItems({"Standard", "Chess960"});

    startModeBox_ = new QComboBox(this);
    startModeBox_->addItems({"Start Position", "FEN", "Chess960 SP"});

    fenEdit_ = new QLineEdit(this);
    chess960Spin_ = new QSpinBox(this);
    chess960Spin_->setRange(0, 959);
    chess960Spin_->setValue(518);

    baseMinutesSpin_ = new QSpinBox(this);
    baseMinutesSpin_->setRange(0, 180);
    baseMinutesSpin_->setValue(preferences.defaultBaseMinutes);

    incrementSecondsSpin_ = new QSpinBox(this);
    incrementSecondsSpin_->setRange(0, 60);
    incrementSecondsSpin_->setValue(preferences.defaultIncrementSeconds);

    drawThresholdSpin_ = new QSpinBox(this);
    drawThresholdSpin_->setRange(0, 2000);
    drawThresholdSpin_->setValue(20);
    drawStreakSpin_ = new QSpinBox(this);
    drawStreakSpin_->setRange(0, 50);
    drawStreakSpin_->setValue(6);
    drawMinMovesSpin_ = new QSpinBox(this);
    drawMinMovesSpin_->setRange(0, 200);
    drawMinMovesSpin_->setValue(20);
    winThresholdSpin_ = new QSpinBox(this);
    winThresholdSpin_->setRange(0, 5000);
    winThresholdSpin_->setValue(600);
    winStreakSpin_ = new QSpinBox(this);
    winStreakSpin_->setRange(0, 50);
    winStreakSpin_->setValue(6);
    maxMovesSpin_ = new QSpinBox(this);
    maxMovesSpin_->setRange(0, 500);
    maxMovesSpin_->setValue(0);

    auto* playersGroup = new QGroupBox("Players", this);
    auto* playersForm = new QFormLayout(playersGroup);
    playersForm->addRow("White", whitePlayerBox_);
    playersForm->addRow("White Name", whiteNameEdit_);
    playersForm->addRow("White Engine", whiteEngineBox_);
    playersForm->addRow("Black", blackPlayerBox_);
    playersForm->addRow("Black Name", blackNameEdit_);
    playersForm->addRow("Black Engine", blackEngineBox_);
    contentLayout->addWidget(playersGroup);

    auto* startGroup = new QGroupBox("Start Position", this);
    auto* startForm = new QFormLayout(startGroup);
    startForm->addRow("Variant", variantBox_);
    startForm->addRow("Start", startModeBox_);
    startForm->addRow("FEN", fenEdit_);
    startForm->addRow("Chess960 SP", chess960Spin_);
    contentLayout->addWidget(startGroup);

    auto* clockGroup = new QGroupBox("Clock", this);
    auto* clockForm = new QFormLayout(clockGroup);
    clockForm->addRow("Base (min)", baseMinutesSpin_);
    clockForm->addRow("Increment (sec)", incrementSecondsSpin_);
    contentLayout->addWidget(clockGroup);

    auto* adjudicationGroup = new QGroupBox("Adjudication", this);
    auto* adjudicationForm = new QFormLayout(adjudicationGroup);
    adjudicationForm->addRow("Draw Threshold (cp)", drawThresholdSpin_);
    adjudicationForm->addRow("Draw Streak", drawStreakSpin_);
    adjudicationForm->addRow("Draw Min Move", drawMinMovesSpin_);
    adjudicationForm->addRow("Win Threshold (cp)", winThresholdSpin_);
    adjudicationForm->addRow("Win Streak", winStreakSpin_);
    adjudicationForm->addRow("Max Moves (0=off)", maxMovesSpin_);
    contentLayout->addWidget(adjudicationGroup);

    validationLabel_ = new QLabel(this);
    validationLabel_->setProperty("tempoRole", "danger");
    validationLabel_->setWordWrap(true);
    validationLabel_->setVisible(false);
    contentLayout->addWidget(validationLabel_);
    contentLayout->addStretch(1);
    layout->addWidget(createDialogScrollArea(content, this), 1);

    auto updateVisibility = [this]() {
        fenEdit_->setEnabled(startModeBox_->currentIndex() == 1);
        chess960Spin_->setEnabled(startModeBox_->currentIndex() == 2 || variantBox_->currentIndex() == 1);
        whiteEngineBox_->setEnabled(whitePlayerBox_->currentIndex() == 1);
        blackEngineBox_->setEnabled(blackPlayerBox_->currentIndex() == 1);
    };
    connect(startModeBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, updateVisibility);
    connect(variantBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, updateVisibility]() {
        if (variantBox_->currentIndex() == 1 && startModeBox_->currentIndex() == 0) {
            startModeBox_->setCurrentIndex(2);
        }
        updateVisibility();
    });
    connect(whitePlayerBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, updateVisibility);
    connect(blackPlayerBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, updateVisibility);
    updateVisibility();

    auto* cancelButton = new QPushButton("Cancel", this);
    auto* primaryButton = new QPushButton("Start Game", this);
    connect(primaryButton, &QPushButton::clicked, this, &NewGameDialog::accept);
    connect(cancelButton, &QPushButton::clicked, this, &NewGameDialog::reject);
    layout->addLayout(createDialogButtonRow(cancelButton, primaryButton));
    polishDialogControls(this);
    fitDialogToScreen(this, QSize(640, 720));

    QWidget::setTabOrder(whitePlayerBox_, whiteNameEdit_);
    QWidget::setTabOrder(whiteNameEdit_, whiteEngineBox_);
    QWidget::setTabOrder(whiteEngineBox_, blackPlayerBox_);
    QWidget::setTabOrder(blackPlayerBox_, blackNameEdit_);
    QWidget::setTabOrder(blackNameEdit_, blackEngineBox_);
    QWidget::setTabOrder(blackEngineBox_, variantBox_);
    QWidget::setTabOrder(variantBox_, startModeBox_);
    QWidget::setTabOrder(startModeBox_, fenEdit_);
    QWidget::setTabOrder(fenEdit_, chess960Spin_);
    QWidget::setTabOrder(chess960Spin_, baseMinutesSpin_);
    QWidget::setTabOrder(baseMinutesSpin_, incrementSecondsSpin_);
    QWidget::setTabOrder(incrementSecondsSpin_, drawThresholdSpin_);
    QWidget::setTabOrder(drawThresholdSpin_, drawStreakSpin_);
    QWidget::setTabOrder(drawStreakSpin_, drawMinMovesSpin_);
    QWidget::setTabOrder(drawMinMovesSpin_, winThresholdSpin_);
    QWidget::setTabOrder(winThresholdSpin_, winStreakSpin_);
    QWidget::setTabOrder(winStreakSpin_, maxMovesSpin_);
    QWidget::setTabOrder(maxMovesSpin_, cancelButton);
    QWidget::setTabOrder(cancelButton, primaryButton);
}

tempo::core::Expected<tempo::match::PlayerSpec, QString> NewGameDialog::buildPlayer(int sideIndex) const {
    const bool isWhite = sideIndex == 0;
    const QComboBox* playerBox = isWhite ? whitePlayerBox_ : blackPlayerBox_;
    const QComboBox* engineBox = isWhite ? whiteEngineBox_ : blackEngineBox_;
    const QString enteredName = (isWhite ? whiteNameEdit_ : blackNameEdit_)->text().trimmed();
    const std::string fallbackName = isWhite ? "White" : "Black";
    const std::string displayName = enteredName.isEmpty() ? fallbackName : enteredName.toStdString();

    if (playerBox->currentIndex() == 0) {
        return tempo::match::PlayerSpec{
            tempo::match::PlayerKind::Human,
            displayName,
            std::nullopt};
    }

    if (engines_.empty() || engineBox->currentIndex() < 0 ||
        engineBox->currentIndex() >= static_cast<int>(engines_.size())) {
        return QStringLiteral("Select an engine for each engine side");
    }

    const auto& definition = engines_[static_cast<std::size_t>(engineBox->currentIndex())];
    const std::string engineName = definition.name.empty() ? definition.detectedName : definition.name;
    const std::string name = enteredName.isEmpty() ? engineName : displayName;
    return tempo::match::PlayerSpec{tempo::match::PlayerKind::Engine, name, definition};
}

tempo::core::Expected<NewGameDialog::Config, QString> NewGameDialog::buildConfig() const {
    Config config;
    auto white = buildPlayer(0);
    if (!white.hasValue()) {
        return white.error();
    }
    auto black = buildPlayer(1);
    if (!black.hasValue()) {
        return black.error();
    }
    config.white = white.value();
    config.black = black.value();

    if (startModeBox_->currentIndex() == 1) {
        auto board = tempo::core::Board::fromFen(fenEdit_->text().toStdString());
        if (!board.hasValue()) {
            return QStringLiteral("Invalid FEN");
        }
        config.startPosition.board = board.value();
        config.startPosition.openingSource = "FEN";
    } else if (startModeBox_->currentIndex() == 2 || variantBox_->currentIndex() == 1) {
        const tempo::core::Chess960Rules rules(chess960Spin_->value());
        config.startPosition.board = rules.initialBoard();
        config.startPosition.openingSource = "Chess960 SP " + std::to_string(chess960Spin_->value());
    } else {
        config.startPosition = tempo::match::StartPosition::standard();
    }

    config.timeControl.periods = {{0, baseMinutesSpin_->value() * 60 * 1000, false}};
    config.timeControl.incrementMs = incrementSecondsSpin_->value() * 1000;

    config.adjudication.drawScoreThresholdCp = drawThresholdSpin_->value();
    config.adjudication.drawScoreMoves = drawStreakSpin_->value();
    config.adjudication.drawMinimumFullMoves = drawMinMovesSpin_->value();
    config.adjudication.resignScoreThresholdCp = winThresholdSpin_->value();
    config.adjudication.resignScoreMoves = winStreakSpin_->value();
    if (maxMovesSpin_->value() > 0) {
        config.adjudication.maxMoves = maxMovesSpin_->value();
    }
    return config;
}

void NewGameDialog::accept() {
    const auto config = buildConfig();
    if (!config.hasValue()) {
        validationLabel_->setText(config.error());
        validationLabel_->setVisible(true);
        QMessageBox::warning(this, "Invalid Start Position", config.error());
        return;
    }

    validationLabel_->clear();
    validationLabel_->setVisible(false);
    QDialog::accept();
}

}  // namespace tempo::gui
