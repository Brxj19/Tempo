#include "gui/dialogs/preferences_dialog.hpp"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QSpinBox>
#include <QVBoxLayout>

namespace tempo::gui {

PreferencesDialog::PreferencesDialog(const GuiPreferences& preferences, QWidget* parent)
    : QDialog(parent) {
    setWindowTitle("Preferences");

    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;

    appThemeBox_ = new QComboBox(this);
    appThemeBox_->addItems({"Light", "Dark"});
    appThemeBox_->setCurrentIndex(preferences.appTheme == AppTheme::Dark ? 1 : 0);

    boardThemeBox_ = new QComboBox(this);
    boardThemeBox_->addItems({"Classic", "Forest", "Slate"});
    boardThemeBox_->setCurrentIndex(static_cast<int>(preferences.boardTheme));

    pieceSetBox_ = new QComboBox(this);
    pieceSetBox_->addItems({"Unicode"});
    pieceSetBox_->setCurrentText(preferences.pieceSet);

    baseMinutesSpin_ = new QSpinBox(this);
    baseMinutesSpin_->setRange(0, 180);
    baseMinutesSpin_->setValue(preferences.defaultBaseMinutes);

    incrementSecondsSpin_ = new QSpinBox(this);
    incrementSecondsSpin_->setRange(0, 60);
    incrementSecondsSpin_->setValue(preferences.defaultIncrementSeconds);

    lowTimeWarningSpin_ = new QSpinBox(this);
    lowTimeWarningSpin_->setRange(1, 60);
    lowTimeWarningSpin_->setValue(preferences.lowTimeWarningSeconds);

    form->addRow("App Theme", appThemeBox_);
    form->addRow("Board Theme", boardThemeBox_);
    form->addRow("Piece Set", pieceSetBox_);
    form->addRow("Default Base (min)", baseMinutesSpin_);
    form->addRow("Default Increment (sec)", incrementSecondsSpin_);
    form->addRow("Low-Time Warning (sec)", lowTimeWarningSpin_);
    layout->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &PreferencesDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &PreferencesDialog::reject);
    layout->addWidget(buttons);
}

GuiPreferences PreferencesDialog::preferences() const {
    GuiPreferences updated;
    updated.appTheme = appThemeBox_->currentIndex() == 1 ? AppTheme::Dark : AppTheme::Light;
    updated.boardTheme = static_cast<BoardThemePreset>(boardThemeBox_->currentIndex());
    updated.pieceSet = pieceSetBox_->currentText();
    updated.defaultBaseMinutes = baseMinutesSpin_->value();
    updated.defaultIncrementSeconds = incrementSecondsSpin_->value();
    updated.lowTimeWarningSeconds = lowTimeWarningSpin_->value();
    return updated;
}

}  // namespace tempo::gui
