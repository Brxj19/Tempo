#include "gui/dialogs/new_game_dialog.hpp"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QSpinBox>
#include <QVBoxLayout>

#include "core/variant.hpp"

namespace tempo::gui {

NewGameDialog::NewGameDialog(
    const GuiPreferences& preferences,
    const std::vector<tempo::engine::EngineDefinition>& engines,
    QWidget* parent)
    : QDialog(parent),
      engines_(engines) {
    setWindowTitle("New Game");

    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;

    whitePlayerBox_ = new QComboBox(this);
    whitePlayerBox_->addItems({"Human", "Engine"});
    blackPlayerBox_ = new QComboBox(this);
    blackPlayerBox_->addItems({"Human", "Engine"});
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

    form->addRow("White", whitePlayerBox_);
    form->addRow("White Engine", whiteEngineBox_);
    form->addRow("Black", blackPlayerBox_);
    form->addRow("Black Engine", blackEngineBox_);
    form->addRow("Variant", variantBox_);
    form->addRow("Start", startModeBox_);
    form->addRow("FEN", fenEdit_);
    form->addRow("Chess960 SP", chess960Spin_);
    form->addRow("Base (min)", baseMinutesSpin_);
    form->addRow("Increment (sec)", incrementSecondsSpin_);
    form->addRow("Draw Threshold (cp)", drawThresholdSpin_);
    form->addRow("Draw Streak", drawStreakSpin_);
    form->addRow("Draw Min Move", drawMinMovesSpin_);
    form->addRow("Win Threshold (cp)", winThresholdSpin_);
    form->addRow("Win Streak", winStreakSpin_);
    form->addRow("Max Moves (0=off)", maxMovesSpin_);
    layout->addLayout(form);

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

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &NewGameDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &NewGameDialog::reject);
    layout->addWidget(buttons);
}

tempo::core::Expected<tempo::match::PlayerSpec, QString> NewGameDialog::buildPlayer(int sideIndex) const {
    const bool isWhite = sideIndex == 0;
    const QComboBox* playerBox = isWhite ? whitePlayerBox_ : blackPlayerBox_;
    const QComboBox* engineBox = isWhite ? whiteEngineBox_ : blackEngineBox_;

    if (playerBox->currentIndex() == 0) {
        return tempo::match::PlayerSpec{
            tempo::match::PlayerKind::Human,
            isWhite ? "White" : "Black",
            std::nullopt};
    }

    if (engines_.empty() || engineBox->currentIndex() < 0 ||
        engineBox->currentIndex() >= static_cast<int>(engines_.size())) {
        return QStringLiteral("Select an engine for each engine side");
    }

    const auto& definition = engines_[static_cast<std::size_t>(engineBox->currentIndex())];
    const std::string name = definition.name.empty() ? definition.detectedName : definition.name;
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
        QMessageBox::warning(this, "Invalid Start Position", config.error());
        return;
    }

    QDialog::accept();
}

}  // namespace tempo::gui
