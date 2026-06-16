#include "gui/settings.hpp"

#include <QDir>
#include <QFileInfo>
#include <QSettings>

#include "gui/board/piece_set_registry.hpp"

namespace tempo::gui {

GuiPreferences loadPreferences(QSettings& settings) {
    GuiPreferences preferences;
    preferences.appTheme = settings.value("preferences/appTheme", "light").toString() == "dark"
        ? AppTheme::Dark
        : AppTheme::Light;

    const QString boardTheme = settings.value("preferences/boardTheme", "classic").toString();
    if (boardTheme == "forest") {
        preferences.boardTheme = BoardThemePreset::Forest;
    } else if (boardTheme == "slate") {
        preferences.boardTheme = BoardThemePreset::Slate;
    } else {
        preferences.boardTheme = BoardThemePreset::Classic;
    }

    preferences.pieceSet = settings.value("preferences/pieceSet", preferences.pieceSet).toString();
    preferences.pieceSet = resolveBundledPieceSetId(preferences.pieceSet);
    preferences.defaultBaseMinutes = settings.value("preferences/defaultBaseMinutes", preferences.defaultBaseMinutes).toInt();
    preferences.defaultIncrementSeconds = settings.value("preferences/defaultIncrementSeconds", preferences.defaultIncrementSeconds).toInt();
    preferences.lowTimeWarningSeconds = settings.value("preferences/lowTimeWarningSeconds", preferences.lowTimeWarningSeconds).toInt();
    preferences.boardFlipped = settings.value("preferences/boardFlipped", preferences.boardFlipped).toBool();
    return preferences;
}

void savePreferences(QSettings& settings, const GuiPreferences& preferences) {
    settings.setValue("preferences/appTheme", preferences.appTheme == AppTheme::Dark ? "dark" : "light");

    QString boardTheme = "classic";
    if (preferences.boardTheme == BoardThemePreset::Forest) {
        boardTheme = "forest";
    } else if (preferences.boardTheme == BoardThemePreset::Slate) {
        boardTheme = "slate";
    }

    settings.setValue("preferences/boardTheme", boardTheme);
    settings.setValue("preferences/pieceSet", resolveBundledPieceSetId(preferences.pieceSet));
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
