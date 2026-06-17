#pragma once

#include <QDialog>

#include "gui/settings.hpp"

class QComboBox;
class QLineEdit;
class QListWidget;
class QSpinBox;

namespace tempo::gui {

class BoardWidget;

class PreferencesDialog : public QDialog {
    Q_OBJECT

public:
    explicit PreferencesDialog(const GuiPreferences& preferences, QWidget* parent = nullptr);

    [[nodiscard]] GuiPreferences preferences() const;

private:
    void rebuildAssetLists();
    void updatePreview();
    void selectItemById(QListWidget* listWidget, const QString& id);

    GuiPreferences initialPreferences_;
    QComboBox* appThemeBox_ = nullptr;
    QListWidget* boardThemeList_ = nullptr;
    QListWidget* pieceSetList_ = nullptr;
    QLineEdit* assetRootEdit_ = nullptr;
    BoardWidget* previewBoard_ = nullptr;
    QSpinBox* baseMinutesSpin_ = nullptr;
    QSpinBox* incrementSecondsSpin_ = nullptr;
    QSpinBox* lowTimeWarningSpin_ = nullptr;
};

}  // namespace tempo::gui
