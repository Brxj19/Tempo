#include "gui/dialogs/new_tournament_dialog.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include "gui/dialogs/dialog_chrome.hpp"

namespace tempo::gui {

NewTournamentDialog::NewTournamentDialog(
    const GuiPreferences& preferences,
    const std::vector<tempo::engine::EngineDefinition>& engines,
    QWidget* parent)
    : QDialog(parent),
      engines_(engines) {
    setWindowTitle("New Tournament");
    setAccessibleName(QStringLiteral("New tournament dialog"));

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(12);
    layout->addWidget(createDialogIntro(
        "Choose at least two engines and how they meet.",
        this));

    auto* content = new QWidget(this);
    auto* contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(12);

    enginesList_ = new QListWidget(this);
    enginesList_->setSelectionMode(QAbstractItemView::NoSelection);
    enginesList_->setAccessibleName(QStringLiteral("Tournament engine list"));
    for (const auto& engine : engines_) {
        auto* item = new QListWidgetItem(
            QString::fromStdString(engine.name.empty() ? engine.detectedName : engine.name),
            enginesList_);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Unchecked);
    }
    auto* participantsGroup = new QGroupBox("Engines", this);
    auto* participantsLayout = new QVBoxLayout(participantsGroup);
    participantsLayout->addWidget(enginesList_);
    constexpr int kEngineRows = 5;
    enginesList_->setFixedHeight(kEngineRows * 30 + 10);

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
    connect(openingsPathEdit_, &QLineEdit::textChanged, this, [this](const QString& path) {
        const bool pgn =
            tempo::match::openingFormatForPath(path.trimmed().toStdString()) == tempo::match::OpeningFormat::Pgn;
        openingsFormatBox_->setCurrentIndex(pgn ? 1 : 0);
    });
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

    auto* formatGroup = new QGroupBox("Format and time", this);
    auto* formatForm = new QFormLayout(formatGroup);
    formatForm->addRow("Type", typeBox_);
    formatForm->addRow("Games per pair", gamesSpin_);
    formatForm->addRow("Rounds (0 = usual number)", roundsSpin_);
    formatForm->addRow("Games at the same time", concurrencySpin_);
    formatForm->addRow("Minutes for each engine", baseMinutesSpin_);
    formatForm->addRow("Seconds added per move", incrementSecondsSpin_);

    auto* openingsGroup = new QGroupBox("Openings", this);
    auto* openingsForm = new QFormLayout(openingsGroup);
    openingsForm->addRow("File", openingsRow);
    openingsForm->addRow("File type", openingsFormatBox_);
    openingsForm->addRow("Order", openingsOrderBox_);
    openingsForm->addRow("Same opening with both colours", reversePairsCheck_);

    auto* adjudicationGroup = new QGroupBox("End clear games early", this);
    auto* adjudicationForm = new QFormLayout(adjudicationGroup);
    adjudicationForm->addRow("Draw: score at most (centipawns)", drawThresholdSpin_);
    adjudicationForm->addRow("Draw: moves in a row", drawStreakSpin_);
    adjudicationForm->addRow("Draw: not before move", drawMinMovesSpin_);
    adjudicationForm->addRow("Win: score at least (centipawns)", winThresholdSpin_);
    adjudicationForm->addRow("Win: moves in a row", winStreakSpin_);
    adjudicationForm->addRow("Longest game in moves (0 = no limit)", maxMovesSpin_);

    auto* sprtGroup = new QGroupBox("Is the first engine stronger? (SPRT, two engines only)", this);
    auto* sprtForm = new QFormLayout(sprtGroup);
    sprtForm->addRow("Stop when the test decides", sprtEnabledCheck_);
    sprtForm->addRow("Count pairs of games", pentanomialCheck_);
    sprtForm->addRow("Elo gain that counts as none", elo0Spin_);
    sprtForm->addRow("Elo gain to prove", elo1Spin_);
    sprtForm->addRow("Risk of a false yes", alphaSpin_);
    sprtForm->addRow("Risk of a false no", betaSpin_);

    contentLayout->addWidget(participantsGroup);
    contentLayout->addWidget(formatGroup);
    contentLayout->addWidget(openingsGroup);
    contentLayout->addWidget(adjudicationGroup);
    contentLayout->addWidget(sprtGroup);

    validationLabel_ = new QLabel(this);
    validationLabel_->setProperty("tempoRole", "danger");
    validationLabel_->setWordWrap(true);
    validationLabel_->setVisible(false);
    contentLayout->addWidget(validationLabel_);
    contentLayout->addStretch(1);
    layout->addWidget(createDialogScrollArea(content, this), 1);

    auto* cancelButton = new QPushButton("Cancel", this);
    auto* primaryButton = new QPushButton("Start Tournament", this);
    connect(primaryButton, &QPushButton::clicked, this, &NewTournamentDialog::accept);
    connect(cancelButton, &QPushButton::clicked, this, &NewTournamentDialog::reject);
    layout->addLayout(createDialogButtonRow(cancelButton, primaryButton));
    polishDialogControls(this);
    fitDialogToScreen(this, QSize(600, 740));

    QWidget::setTabOrder(enginesList_, typeBox_);
    QWidget::setTabOrder(typeBox_, gamesSpin_);
    QWidget::setTabOrder(gamesSpin_, roundsSpin_);
    QWidget::setTabOrder(roundsSpin_, concurrencySpin_);
    QWidget::setTabOrder(concurrencySpin_, baseMinutesSpin_);
    QWidget::setTabOrder(baseMinutesSpin_, incrementSecondsSpin_);
    QWidget::setTabOrder(incrementSecondsSpin_, openingsPathEdit_);
    QWidget::setTabOrder(openingsPathEdit_, openingsFormatBox_);
    QWidget::setTabOrder(openingsFormatBox_, openingsOrderBox_);
    QWidget::setTabOrder(openingsOrderBox_, reversePairsCheck_);
    QWidget::setTabOrder(reversePairsCheck_, drawThresholdSpin_);
    QWidget::setTabOrder(drawThresholdSpin_, drawStreakSpin_);
    QWidget::setTabOrder(drawStreakSpin_, drawMinMovesSpin_);
    QWidget::setTabOrder(drawMinMovesSpin_, winThresholdSpin_);
    QWidget::setTabOrder(winThresholdSpin_, winStreakSpin_);
    QWidget::setTabOrder(winStreakSpin_, maxMovesSpin_);
    QWidget::setTabOrder(maxMovesSpin_, sprtEnabledCheck_);
    QWidget::setTabOrder(sprtEnabledCheck_, pentanomialCheck_);
    QWidget::setTabOrder(pentanomialCheck_, elo0Spin_);
    QWidget::setTabOrder(elo0Spin_, elo1Spin_);
    QWidget::setTabOrder(elo1Spin_, alphaSpin_);
    QWidget::setTabOrder(alphaSpin_, betaSpin_);
    QWidget::setTabOrder(betaSpin_, cancelButton);
    QWidget::setTabOrder(cancelButton, primaryButton);
}

tempo::core::Expected<tempo::tournament::TournamentConfig, QString> NewTournamentDialog::buildConfig() const {
    tempo::tournament::TournamentConfig config;
    config.gamesPerEncounter = gamesSpin_->value();
    config.rounds = roundsSpin_->value();
    config.concurrency = concurrencySpin_->value();
    const int incrementMs = incrementSecondsSpin_->value() * 1000;
    // With no minutes the first move has the time of the increment.
    const int baseMs = baseMinutesSpin_->value() > 0 ? baseMinutesSpin_->value() * 60 * 1000 : incrementMs;
    if (baseMs > 0) {
        config.timeControl.periods = {{0, baseMs, false}};
        config.timeControl.incrementMs = incrementMs;
    } else {
        return QStringLiteral("Give the engines some time");
    }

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
    config.openings.path = openingsPathEdit_->text().trimmed().toStdString();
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
        validationLabel_->setText(config.error());
        validationLabel_->setVisible(true);
        QMessageBox::warning(this, "Invalid Tournament", config.error());
        return;
    }
    validationLabel_->clear();
    validationLabel_->setVisible(false);
    QDialog::accept();
}

}  // namespace tempo::gui
