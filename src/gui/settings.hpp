#pragma once

#include <QString>

#include "match/clock.hpp"

class QSettings;

namespace tempo::gui {

enum class AppTheme {
    Light,
    Dark
};

struct GuiPreferences {
    AppTheme appTheme = AppTheme::Light;
    QString boardTheme = "classic";
    QString pieceSet = "rhosgfx";
    QString assetRoot;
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
