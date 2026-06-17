#include "gui/dialogs/new_tournament_dialog.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace tempo::gui {

NewTournamentDialog::NewTournamentDialog(
    const GuiPreferences& preferences,
    const std::vector<tempo::engine::EngineDefinition>& engines,
    QWidget* parent)
    : QDialog(parent),
      engines_(engines) {
    setWindowTitle("New Tournament");

    auto* layout = new QVBoxLayout(this);
    enginesList_ = new QListWidget(this);
    enginesList_->setSelectionMode(QAbstractItemView::NoSelection);
    for (const auto& engine : engines_) {
        auto* item = new QListWidgetItem(
            QString::fromStdString(engine.name.empty() ? engine.detectedName : engine.name),
            enginesList_);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Unchecked);
    }

    auto* form = new QFormLayout;
    typeBox_ = new QComboBox(this);
    typeBox_->addItems({"Round Robin", "Gauntlet", "Knockout", "Swiss"});
    gamesSpin_ = new QSpinBox(this);
    gamesSpin_->setRange(1, 20);
    gamesSpin_->setValue(2);
    roundsSpin_ = new QSpinBox(this);
    roundsSpin_->setRange(0, 20);
    roundsSpin_->setValue(1);
    concurrencySpin_ = new QSpinBox(this);
    concurrencySpin_->setRange(1, 32);
    concurrencySpin_->setValue(2);
    baseMinutesSpin_ = new QSpinBox(this);
    baseMinutesSpin_->setRange(0, 180);
    baseMinutesSpin_->setValue(preferences.defaultBaseMinutes);
    incrementSecondsSpin_ = new QSpinBox(this);
    incrementSecondsSpin_->setRange(0, 60);
    incrementSecondsSpin_->setValue(preferences.defaultIncrementSeconds);

    openingsPathEdit_ = new QLineEdit(this);
    auto* browseButton = new QPushButton("Browse...", this);
    connect(browseButton, &QPushButton::clicked, this, [this]() {
        const QString path = QFileDialog::getOpenFileName(this, "Open Opening Suite", {}, "Opening Files (*.epd *.pgn)");
        if (!path.isEmpty()) {
            openingsPathEdit_->setText(path);
        }
    });
    auto* openingsRow = new QWidget(this);
    auto* openingsLayout = new QHBoxLayout(openingsRow);
    openingsLayout->setContentsMargins(0, 0, 0, 0);
    openingsLayout->addWidget(openingsPathEdit_);
    openingsLayout->addWidget(browseButton);

    openingsFormatBox_ = new QComboBox(this);
    openingsFormatBox_->addItems({"EPD", "PGN"});
    openingsOrderBox_ = new QComboBox(this);
    openingsOrderBox_->addItems({"Sequential", "Seeded Random"});
    reversePairsCheck_ = new QCheckBox(this);
    reversePairsCheck_->setChecked(true);

    sprtEnabledCheck_ = new QCheckBox(this);
    pentanomialCheck_ = new QCheckBox(this);
    elo0Spin_ = new QDoubleSpinBox(this);
    elo0Spin_->setRange(-100.0, 100.0);
    elo1Spin_ = new QDoubleSpinBox(this);
    elo1Spin_->setRange(-100.0, 100.0);
    elo1Spin_->setValue(5.0);
    alphaSpin_ = new QDoubleSpinBox(this);
    alphaSpin_->setRange(0.001, 0.5);
    alphaSpin_->setSingleStep(0.01);
    alphaSpin_->setValue(0.05);
    betaSpin_ = new QDoubleSpinBox(this);
    betaSpin_->setRange(0.001, 0.5);
    betaSpin_->setSingleStep(0.01);
    betaSpin_->setValue(0.05);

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
    maxMovesSpin_->setRange(0, 1000);
    maxMovesSpin_->setValue(0);

    form->addRow("Type", typeBox_);
    form->addRow("Games / Encounter", gamesSpin_);
    form->addRow("Rounds (0=default)", roundsSpin_);
    form->addRow("Concurrency", concurrencySpin_);
    form->addRow("Base (min)", baseMinutesSpin_);
    form->addRow("Increment (sec)", incrementSecondsSpin_);
    form->addRow("Openings", openingsRow);
    form->addRow("Opening Format", openingsFormatBox_);
    form->addRow("Opening Order", openingsOrderBox_);
    form->addRow("Reverse Pairs", reversePairsCheck_);
    form->addRow("Draw Threshold (cp)", drawThresholdSpin_);
    form->addRow("Draw Streak", drawStreakSpin_);
    form->addRow("Draw Min Moves", drawMinMovesSpin_);
    form->addRow("Win Threshold (cp)", winThresholdSpin_);
    form->addRow("Win Streak", winStreakSpin_);
    form->addRow("Max Moves (0=off)", maxMovesSpin_);
    form->addRow("SPRT", sprtEnabledCheck_);
    form->addRow("Use Pentanomial", pentanomialCheck_);
    form->addRow("elo0", elo0Spin_);
    form->addRow("elo1", elo1Spin_);
    form->addRow("alpha", alphaSpin_);
    form->addRow("beta", betaSpin_);

    layout->addWidget(enginesList_);
    layout->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &NewTournamentDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &NewTournamentDialog::reject);
    layout->addWidget(buttons);
}

tempo::core::Expected<tempo::tournament::TournamentConfig, QString> NewTournamentDialog::buildConfig() const {
    tempo::tournament::TournamentConfig config;
    config.gamesPerEncounter = gamesSpin_->value();
    config.rounds = roundsSpin_->value();
    config.concurrency = concurrencySpin_->value();
    config.timeControl.periods = {{0, baseMinutesSpin_->value() * 60 * 1000, false}};
    config.timeControl.incrementMs = incrementSecondsSpin_->value() * 1000;

    switch (typeBox_->currentIndex()) {
    case 0:
        config.type = tempo::tournament::TournamentType::RoundRobin;
        break;
    case 1:
        config.type = tempo::tournament::TournamentType::Gauntlet;
        break;
    case 2:
        config.type = tempo::tournament::TournamentType::Knockout;
        break;
    case 3:
        config.type = tempo::tournament::TournamentType::Swiss;
        break;
    }

    for (int row = 0; row < enginesList_->count(); ++row) {
        if (enginesList_->item(row)->checkState() != Qt::Checked) {
            continue;
        }
        tempo::tournament::TournamentParticipant participant;
        participant.name = engines_[static_cast<std::size_t>(row)].name.empty()
            ? engines_[static_cast<std::size_t>(row)].detectedName
            : engines_[static_cast<std::size_t>(row)].name;
        participant.engine = engines_[static_cast<std::size_t>(row)];
        config.participants.push_back(participant);
    }
    if (config.participants.size() < 2U) {
        return QStringLiteral("Select at least two engines.");
    }

    config.openings.enabled = !openingsPathEdit_->text().trimmed().isEmpty();
    config.openings.path = openingsPathEdit_->text().toStdString();
    config.openings.format = openingsFormatBox_->currentIndex() == 0
        ? tempo::match::OpeningFormat::Epd
        : tempo::match::OpeningFormat::Pgn;
    config.openings.order = openingsOrderBox_->currentIndex() == 0
        ? tempo::match::OpeningOrder::Sequential
        : tempo::match::OpeningOrder::SeededRandom;
    config.openings.reversedPairs = reversePairsCheck_->isChecked();

    config.adjudication.drawScoreThresholdCp = drawThresholdSpin_->value();
    config.adjudication.drawScoreMoves = drawStreakSpin_->value();
    config.adjudication.drawMinimumFullMoves = drawMinMovesSpin_->value();
    config.adjudication.resignScoreThresholdCp = winThresholdSpin_->value();
    config.adjudication.resignScoreMoves = winStreakSpin_->value();
    if (maxMovesSpin_->value() > 0) {
        config.adjudication.maxMoves = maxMovesSpin_->value();
    }

    config.sprt.enabled = sprtEnabledCheck_->isChecked() && config.participants.size() == 2U;
    config.sprt.usePentanomial = pentanomialCheck_->isChecked();
    config.sprt.elo0 = elo0Spin_->value();
    config.sprt.elo1 = elo1Spin_->value();
    config.sprt.alpha = alphaSpin_->value();
    config.sprt.beta = betaSpin_->value();
    return config;
}

void NewTournamentDialog::accept() {
    const auto config = buildConfig();
    if (!config.hasValue()) {
        QMessageBox::warning(this, "Invalid Tournament", config.error());
        return;
    }
    QDialog::accept();
}

}  // namespace tempo::gui
