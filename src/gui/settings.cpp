#include "gui/settings.hpp"

#include <QDir>
#include <QFileInfo>
#include <QSettings>

#include "gui/board/asset_search.hpp"
#include "gui/board/board_theme_registry.hpp"
#include "gui/board/piece_set_registry.hpp"

namespace tempo::gui {

GuiPreferences loadPreferences(QSettings& settings) {
    GuiPreferences preferences;
    preferences.appTheme = settings.value("preferences/appTheme", "light").toString() == "dark"
        ? AppTheme::Dark
        : AppTheme::Light;

    preferences.assetRoot = settings.value("preferences/assetRoot", preferences.assetRoot).toString();
    preferences.boardTheme = settings.value("preferences/boardTheme", preferences.boardTheme).toString();
    preferences.pieceSet = settings.value("preferences/pieceSet", preferences.pieceSet).toString();
    preferences.boardTheme = resolveBoardThemeId(preferences.boardTheme, preferences.assetRoot);
    preferences.pieceSet = resolvePieceSetId(preferences.pieceSet, preferences.assetRoot);
    preferences.defaultBaseMinutes = settings.value("preferences/defaultBaseMinutes", preferences.defaultBaseMinutes).toInt();
    preferences.defaultIncrementSeconds = settings.value("preferences/defaultIncrementSeconds", preferences.defaultIncrementSeconds).toInt();
    preferences.lowTimeWarningSeconds = settings.value("preferences/lowTimeWarningSeconds", preferences.lowTimeWarningSeconds).toInt();
    preferences.boardFlipped = settings.value("preferences/boardFlipped", preferences.boardFlipped).toBool();
    return preferences;
}

void savePreferences(QSettings& settings, const GuiPreferences& preferences) {
    settings.setValue("preferences/appTheme", preferences.appTheme == AppTheme::Dark ? "dark" : "light");
    settings.setValue("preferences/assetRoot", normalizeAssetRoot(preferences.assetRoot));
    settings.setValue("preferences/boardTheme", resolveBoardThemeId(preferences.boardTheme, preferences.assetRoot));
    settings.setValue("preferences/pieceSet", resolvePieceSetId(preferences.pieceSet, preferences.assetRoot));
    settings.setValue("preferences/defaultBaseMinutes", preferences.defaultBaseMinutes);
    settings.setValue("preferences/defaultIncrementSeconds", preferences.defaultIncrementSeconds);
    settings.setValue("preferences/lowTimeWarningSeconds", preferences.lowTimeWarningSeconds);
    settings.setValue("preferences/boardFlipped", preferences.boardFlipped);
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

}  // namespace tempo::gui
