#pragma once

#include <QDialog>

#include "gui/settings.hpp"

class QComboBox;
class QSpinBox;

namespace tempo::gui {

class PreferencesDialog : public QDialog {
    Q_OBJECT

public:
    explicit PreferencesDialog(const GuiPreferences& preferences, QWidget* parent = nullptr);

    [[nodiscard]] GuiPreferences preferences() const;

private:
    QComboBox* appThemeBox_ = nullptr;
    QComboBox* boardThemeBox_ = nullptr;
    QComboBox* pieceSetBox_ = nullptr;
    QSpinBox* baseMinutesSpin_ = nullptr;
    QSpinBox* incrementSecondsSpin_ = nullptr;
    QSpinBox* lowTimeWarningSpin_ = nullptr;
};

}  // namespace tempo::gui
