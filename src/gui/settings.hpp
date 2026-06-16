#pragma once

#include <QString>

#include "match/clock.hpp"

class QSettings;

namespace tempo::gui {

enum class AppTheme {
    Light,
    Dark
};

enum class BoardThemePreset {
    Classic,
    Forest,
    Slate
};

struct GuiPreferences {
    AppTheme appTheme = AppTheme::Light;
    BoardThemePreset boardTheme = BoardThemePreset::Classic;
    QString pieceSet = "rhosgfx";
    int defaultBaseMinutes = 5;
    int defaultIncrementSeconds = 0;
    int lowTimeWarningSeconds = 10;
    bool boardFlipped = false;
};

[[nodiscard]] GuiPreferences loadPreferences(QSettings& settings);
void savePreferences(QSettings& settings, const GuiPreferences& preferences);
[[nodiscard]] tempo::match::TimeControl defaultTimeControl(const GuiPreferences& preferences);
[[nodiscard]] QString engineRegistryPath(const QSettings& settings);

}  // namespace tempo::gui
