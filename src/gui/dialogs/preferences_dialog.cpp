#include "gui/dialogs/preferences_dialog.hpp"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QSpinBox>
#include <QVBoxLayout>

#include "gui/board/piece_set_registry.hpp"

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
    boardThemeBox_->addItem("Classic", static_cast<int>(BoardThemePreset::Classic));
    boardThemeBox_->addItem("Forest", static_cast<int>(BoardThemePreset::Forest));
    boardThemeBox_->addItem("Slate", static_cast<int>(BoardThemePreset::Slate));
    int boardThemeIndex = boardThemeBox_->findData(static_cast<int>(preferences.boardTheme));
    if (boardThemeIndex < 0) {
        boardThemeIndex = 0;
    }
    boardThemeBox_->setCurrentIndex(boardThemeIndex);

    pieceSetBox_ = new QComboBox(this);
    for (const PieceSet& pieceSet : bundledPieceSets()) {
        pieceSetBox_->addItem(pieceSet.displayName, pieceSet.id);
    }
    const QString resolvedPieceSetId = resolveBundledPieceSetId(preferences.pieceSet);
    int pieceSetIndex = pieceSetBox_->findData(resolvedPieceSetId);
    if (pieceSetIndex < 0) {
        pieceSetIndex = 0;
    }
    pieceSetBox_->setCurrentIndex(pieceSetIndex);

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
    updated.boardTheme = static_cast<BoardThemePreset>(boardThemeBox_->currentData().toInt());
    updated.pieceSet = pieceSetBox_->currentData().toString();
    updated.defaultBaseMinutes = baseMinutesSpin_->value();
    updated.defaultIncrementSeconds = incrementSecondsSpin_->value();
    updated.lowTimeWarningSeconds = lowTimeWarningSpin_->value();
    return updated;
}

}  // namespace tempo::gui
