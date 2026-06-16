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

NewGameDialog::NewGameDialog(const GuiPreferences& preferences, QWidget* parent)
    : QDialog(parent) {
    setWindowTitle("New Hotseat Game");

    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;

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

    form->addRow("Variant", variantBox_);
    form->addRow("Start", startModeBox_);
    form->addRow("FEN", fenEdit_);
    form->addRow("Chess960 SP", chess960Spin_);
    form->addRow("Base (min)", baseMinutesSpin_);
    form->addRow("Increment (sec)", incrementSecondsSpin_);
    layout->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &NewGameDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &NewGameDialog::reject);
    layout->addWidget(buttons);

    auto updateVisibility = [this]() {
        fenEdit_->setEnabled(startModeBox_->currentIndex() == 1);
        chess960Spin_->setEnabled(startModeBox_->currentIndex() == 2);
    };
    connect(startModeBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, updateVisibility);
    connect(variantBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() {
        if (variantBox_->currentIndex() == 1 && startModeBox_->currentIndex() == 0) {
            startModeBox_->setCurrentIndex(2);
        }
    });
    updateVisibility();
}

tempo::core::Expected<NewGameDialog::Config, QString> NewGameDialog::buildConfig() const {
    Config config;
    if (startModeBox_->currentIndex() == 1) {
        auto board = tempo::core::Board::fromFen(fenEdit_->text().toStdString());
        if (!board.hasValue()) {
            return QStringLiteral("Invalid FEN");
        }
        config.startPosition.board = board.value();
        config.startPosition.openingSource = "FEN";
    } else if (startModeBox_->currentIndex() == 2) {
        const tempo::core::Chess960Rules rules(chess960Spin_->value());
        config.startPosition.board = rules.initialBoard();
        config.startPosition.openingSource = "Chess960 SP " + std::to_string(chess960Spin_->value());
    } else if (variantBox_->currentIndex() == 1) {
        const tempo::core::Chess960Rules rules(chess960Spin_->value());
        config.startPosition.board = rules.initialBoard();
        config.startPosition.openingSource = "Chess960 SP " + std::to_string(chess960Spin_->value());
    } else {
        config.startPosition = tempo::match::StartPosition::standard();
    }

    config.timeControl.periods = {{0, baseMinutesSpin_->value() * 60 * 1000, false}};
    config.timeControl.incrementMs = incrementSecondsSpin_->value() * 1000;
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
