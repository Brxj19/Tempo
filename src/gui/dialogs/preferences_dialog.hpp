#pragma once

#include <QDialog>

#include "gui/settings.hpp"

class QComboBox;
class QCheckBox;
class QLineEdit;
class QListWidget;
class QSlider;
class QSpinBox;
class QStackedWidget;

namespace tempo::gui {

class BoardWidget;

class PreferencesDialog : public QDialog {
    Q_OBJECT

public:
    explicit PreferencesDialog(const GuiPreferences& preferences, QWidget* parent = nullptr);

    [[nodiscard]] GuiPreferences preferences() const;

signals:
    void preferencesChanged(const GuiPreferences& preferences);

private:
    [[nodiscard]] GuiPreferences currentPreferences() const;
    void rebuildAssetLists();
    void updatePreview();
    void selectItemById(QListWidget* listWidget, const QString& id);
    void emitLivePreferences();

    GuiPreferences initialPreferences_;
    QListWidget* categoryList_ = nullptr;
    QStackedWidget* pageStack_ = nullptr;
    QComboBox* appThemeBox_ = nullptr;
    QListWidget* boardThemeList_ = nullptr;
    QListWidget* pieceSetList_ = nullptr;
    QLineEdit* assetRootEdit_ = nullptr;
    BoardWidget* previewBoard_ = nullptr;
    QSpinBox* baseMinutesSpin_ = nullptr;
    QSpinBox* incrementSecondsSpin_ = nullptr;
    QSpinBox* lowTimeWarningSpin_ = nullptr;
    QCheckBox* showCoordinatesCheck_ = nullptr;
    QCheckBox* showMoveHintsCheck_ = nullptr;
    QCheckBox* showHighlightsCheck_ = nullptr;
    QCheckBox* highContrastCheck_ = nullptr;
    QCheckBox* animateMovesCheck_ = nullptr;
    QSlider* boardScaleSlider_ = nullptr;
    QSpinBox* boardScaleSpin_ = nullptr;
    QCheckBox* soundEnabledCheck_ = nullptr;
    QCheckBox* soundMutedCheck_ = nullptr;
    QComboBox* soundSetBox_ = nullptr;
    QSpinBox* soundVolumeSpin_ = nullptr;
};

}  // namespace tempo::gui
