#include "gui/settings.hpp"

#include <algorithm>

#include <QDir>
#include <QFileInfo>
#include <QSettings>

#include "gui/board/asset_search.hpp"
#include "gui/board/board_theme_registry.hpp"
#include "gui/board/piece_set_registry.hpp"

namespace tempo::gui {

GuiPreferences loadPreferences(QSettings& settings) {
    GuiPreferences preferences;
    const QString appTheme = settings.value("preferences/appTheme", "system").toString();
    if (appTheme == "dark") {
        preferences.appTheme = AppTheme::Dark;
    } else if (appTheme == "light") {
        preferences.appTheme = AppTheme::Light;
    } else {
        preferences.appTheme = AppTheme::FollowSystem;
    }

    preferences.assetRoot = settings.value("preferences/assetRoot", preferences.assetRoot).toString();
    preferences.boardTheme = settings.value("preferences/boardTheme", preferences.boardTheme).toString();
    preferences.pieceSet = settings.value("preferences/pieceSet", preferences.pieceSet).toString();
    preferences.boardTheme = resolveBoardThemeId(preferences.boardTheme, preferences.assetRoot);
    preferences.pieceSet = resolvePieceSetId(preferences.pieceSet, preferences.assetRoot);
    preferences.defaultBaseMinutes = settings.value("preferences/defaultBaseMinutes", preferences.defaultBaseMinutes).toInt();
    preferences.defaultIncrementSeconds = settings.value("preferences/defaultIncrementSeconds", preferences.defaultIncrementSeconds).toInt();
    preferences.lowTimeWarningSeconds = settings.value("preferences/lowTimeWarningSeconds", preferences.lowTimeWarningSeconds).toInt();
    preferences.boardFlipped = settings.value("preferences/boardFlipped", preferences.boardFlipped).toBool();
    preferences.showCoordinates = settings.value("preferences/showCoordinates", preferences.showCoordinates).toBool();
    preferences.showMoveHints = settings.value("preferences/showMoveHints", preferences.showMoveHints).toBool();
    preferences.showSquareHighlights = settings.value("preferences/showSquareHighlights", preferences.showSquareHighlights).toBool();
    preferences.highContrastBoard = settings.value("preferences/highContrastBoard", preferences.highContrastBoard).toBool();
    preferences.animateMoves = settings.value("preferences/animateMoves", preferences.animateMoves).toBool();
    preferences.boardScalePercent = settings.value("preferences/boardSizePercent", preferences.boardScalePercent).toInt();
    preferences.analysisEngine = settings.value("analysis/engine").toString();
    preferences.analysisLines = std::clamp(settings.value("analysis/lines", preferences.analysisLines).toInt(), 1, 5);
    preferences.analysisDetails = settings.value("analysis/details", preferences.analysisDetails).toBool();
    preferences.drawingHintSeen = settings.value("hints/drawingSeen", preferences.drawingHintSeen).toBool();
    preferences.soundsEnabled = settings.value("preferences/soundsEnabled", preferences.soundsEnabled).toBool();
    preferences.soundsMuted = settings.value("preferences/soundsMuted", preferences.soundsMuted).toBool();
    preferences.soundVolume = settings.value("preferences/soundVolume", preferences.soundVolume).toInt();
    preferences.soundSet = settings.value("preferences/soundSet", preferences.soundSet).toString();
    return preferences;
}

void savePreferences(QSettings& settings, const GuiPreferences& preferences) {
    QString appTheme = "system";
    if (preferences.appTheme == AppTheme::Dark) {
        appTheme = "dark";
    } else if (preferences.appTheme == AppTheme::Light) {
        appTheme = "light";
    }
    settings.setValue("preferences/appTheme", appTheme);
    settings.setValue("preferences/assetRoot", normalizeAssetRoot(preferences.assetRoot));
    settings.setValue("preferences/boardTheme", resolveBoardThemeId(preferences.boardTheme, preferences.assetRoot));
    settings.setValue("preferences/pieceSet", resolvePieceSetId(preferences.pieceSet, preferences.assetRoot));
    settings.setValue("preferences/defaultBaseMinutes", preferences.defaultBaseMinutes);
    settings.setValue("preferences/defaultIncrementSeconds", preferences.defaultIncrementSeconds);
    settings.setValue("preferences/lowTimeWarningSeconds", preferences.lowTimeWarningSeconds);
    settings.setValue("preferences/boardFlipped", preferences.boardFlipped);
    settings.setValue("preferences/showCoordinates", preferences.showCoordinates);
    settings.setValue("preferences/showMoveHints", preferences.showMoveHints);
    settings.setValue("preferences/showSquareHighlights", preferences.showSquareHighlights);
    settings.setValue("preferences/highContrastBoard", preferences.highContrastBoard);
    settings.setValue("preferences/animateMoves", preferences.animateMoves);
    settings.setValue("preferences/boardSizePercent", preferences.boardScalePercent);
    settings.setValue("analysis/engine", preferences.analysisEngine);
    settings.setValue("analysis/lines", preferences.analysisLines);
    settings.setValue("analysis/details", preferences.analysisDetails);
    settings.setValue("hints/drawingSeen", preferences.drawingHintSeen);
    settings.setValue("preferences/soundsEnabled", preferences.soundsEnabled);
    settings.setValue("preferences/soundsMuted", preferences.soundsMuted);
    settings.setValue("preferences/soundVolume", preferences.soundVolume);
    settings.setValue("preferences/soundSet", preferences.soundSet);
}

tempo::match::TimeControl defaultTimeControl(const GuiPreferences& preferences) {
    tempo::match::TimeControl timeControl;
    timeControl.periods = {{0, preferences.defaultBaseMinutes * 60 * 1000, false}};
    timeControl.incrementMs = preferences.defaultIncrementSeconds * 1000;
    return timeControl;
}

QString engineRegistryPath(const QSettings& settings) {
    const QFileInfo settingsFile(settings.fileName());
    return settingsFile.dir().filePath("engines.json");
}

QString databasePath(const QSettings& settings) {
    return QFileInfo(settings.fileName()).dir().filePath("games.db");
}

}  // namespace tempo::gui
