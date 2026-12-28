#pragma once

#include <QString>

#include "match/clock.hpp"

class QSettings;

namespace tempo::gui {

enum class AppTheme {
    FollowSystem,
    Light,
    Dark
};

struct GuiPreferences {
    AppTheme appTheme = AppTheme::FollowSystem;
    QString boardTheme = "texture/wood";
    QString pieceSet = "cburnett";
    QString assetRoot;
    int defaultBaseMinutes = 5;
    int defaultIncrementSeconds = 0;
    int lowTimeWarningSeconds = 10;
    bool boardFlipped = false;
    bool showCoordinates = true;
    bool showMoveHints = true;
    bool showSquareHighlights = true;
    bool highContrastBoard = false;
    bool animateMoves = true;
    int boardScalePercent = 100;
    QString analysisEngine;
    int analysisLines = 3;
    bool analysisDetails = false;
    bool drawingHintSeen = false;
    bool soundsEnabled = false;
    bool soundsMuted = false;
    int soundVolume = 60;
    QString soundSet = "piano";
};

[[nodiscard]] GuiPreferences loadPreferences(QSettings& settings);
void savePreferences(QSettings& settings, const GuiPreferences& preferences);
[[nodiscard]] tempo::match::TimeControl defaultTimeControl(const GuiPreferences& preferences);
[[nodiscard]] QString engineRegistryPath(const QSettings& settings);
/// The file with all games, beside the settings.
[[nodiscard]] QString databasePath(const QSettings& settings);

}  // namespace tempo::gui
