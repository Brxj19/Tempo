#include "engine/settings_store.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace tempo::engine {
namespace {

constexpr const char* kOrganisation = "Tempo";
constexpr const char* kOldOrganisation = "OpenAI";
constexpr const char* kApplication = "Tempo";
constexpr const char* kEngineList = "engines.json";

QString engineListBeside(const QSettings& settings) {
    return QFileInfo(settings.fileName()).dir().filePath(kEngineList);
}

void copyOldSettings(QSettings& settings) {
    QSettings old(kOldOrganisation, kApplication);
    old.setFallbacksEnabled(false);
    for (const QString& key : old.allKeys()) {
        settings.setValue(key, old.value(key));
    }

    // On a Mac both lists are the same file.
    const QString oldList = engineListBeside(old);
    const QString list = engineListBeside(settings);
    if (QFile::exists(oldList) && !QFile::exists(list)) {
        QDir().mkpath(QFileInfo(list).path());
        QFile::copy(oldList, list);
    }
    settings.setValue("settings/oldSettingsCopied", true);
}

}  // namespace

std::unique_ptr<QSettings> openSettings() {
    auto settings = std::make_unique<QSettings>(kOrganisation, kApplication);
    settings->setFallbacksEnabled(false);
    if (settings->allKeys().isEmpty()) {
        copyOldSettings(*settings);
    }
    return settings;
}

}  // namespace tempo::engine
