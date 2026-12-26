#include "tui/engine_choice.hpp"

#include <utility>

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

namespace tempo::tui {
namespace {

using tempo::core::Expected;
using tempo::engine::EngineDefinition;
using tempo::engine::EngineProtocol;
using tempo::engine::EngineRegistry;

constexpr const char* kLastEngineKey = "tui/engine";

// The same places as in the desktop app, see src/gui/settings.cpp
QSettings settings() {
    return QSettings("OpenAI", "Tempo");
}

std::string listPath() {
    return QFileInfo(settings().fileName()).dir().filePath("engines.json").toStdString();
}

}  // namespace

std::string engineTitle(const EngineDefinition& engine) {
    if (!engine.name.empty()) {
        return engine.name;
    }
    if (!engine.detectedName.empty()) {
        return engine.detectedName;
    }
    return QFileInfo(QString::fromStdString(engine.executablePath)).fileName().toStdString();
}

EngineChoice::EngineChoice() {
    const std::string path = listPath();
    if (!QFileInfo::exists(QString::fromStdString(path))) {
        return;
    }
    auto loaded = EngineRegistry::load(path);
    if (loaded.hasValue()) {
        all_ = std::move(loaded.value());
    } else {
        listProblem_ = "The engine list can't be read: " + loaded.error();
    }
}

std::vector<EngineDefinition> EngineChoice::engines() const {
    std::vector<EngineDefinition> usable;
    for (const EngineDefinition& engine : all_) {
        if (engine.protocol == EngineProtocol::Uci) {
            usable.push_back(engine);
        }
    }
    return usable;
}

std::optional<EngineDefinition> EngineChoice::preferred() const {
    const std::vector<EngineDefinition> usable = engines();
    const std::string last = settings().value(kLastEngineKey).toString().toStdString();
    for (const EngineDefinition& engine : usable) {
        if (engine.executablePath == last) {
            return engine;
        }
    }
    if (!usable.empty()) {
        return usable.front();
    }
    for (const char* name : {"tce", "stockfish"}) {
        const QString found = QStandardPaths::findExecutable(name);
        if (!found.isEmpty()) {
            auto engine = fromPath(found.toStdString());
            if (engine.hasValue()) {
                return engine.value();
            }
        }
    }
    return std::nullopt;
}

void EngineChoice::remember(const EngineDefinition& engine) const {
    settings().setValue(kLastEngineKey, QString::fromStdString(engine.executablePath));
}

Expected<EngineDefinition, std::string> EngineChoice::fromPath(const std::string& path) {
    const QFileInfo file(QString::fromStdString(path));
    if (!file.exists()) {
        return "There is no file " + path;
    }
    if (!file.isFile() || !file.isExecutable()) {
        return path + " is not a program";
    }
    EngineDefinition engine;
    engine.name = file.completeBaseName().toStdString();
    engine.executablePath = file.absoluteFilePath().toStdString();
    // engines look for their network files next to themselves
    engine.workingDirectory = file.absolutePath().toStdString();
    return engine;
}

Expected<EngineDefinition, std::string> EngineChoice::add(const std::string& path) {
    auto engine = fromPath(path);
    if (!engine.hasValue()) {
        return engine;
    }
    // read again, the desktop app may have changed the list; never write over one that can't be read
    const EngineChoice newest;
    if (!newest.listProblem_.empty()) {
        return newest.listProblem_;
    }
    for (const EngineDefinition& known : newest.engines()) {
        if (known.executablePath == engine.value().executablePath) {
            return known;
        }
    }
    std::vector<EngineDefinition> list = newest.all_;
    list.push_back(engine.value());
    QDir().mkpath(QFileInfo(QString::fromStdString(listPath())).path());
    std::string problem;
    if (!EngineRegistry::save(list, listPath(), &problem)) {
        return "The engine list can't be saved: " + problem;
    }
    all_ = std::move(list);
    return engine;
}

}  // namespace tempo::tui
