#include "engine/option.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace tempo::engine {
namespace {

QJsonObject toJson(const EngineDefinition& engine) {
    QJsonObject object;
    object["name"] = QString::fromStdString(engine.name);
    object["executablePath"] = QString::fromStdString(engine.executablePath);
    object["protocol"] = QString::fromStdString(engineProtocolToString(engine.protocol));
    object["workingDirectory"] = QString::fromStdString(engine.workingDirectory);
    object["timeoutStartMs"] = engine.timeoutPolicy.startMs;
    object["timeoutHandshakeMs"] = engine.timeoutPolicy.handshakeMs;
    object["timeoutReadyMs"] = engine.timeoutPolicy.readyMs;
    object["timeoutSearchMs"] = engine.timeoutPolicy.searchMs;
    object["timeoutQuitMs"] = engine.timeoutPolicy.quitMs;
    object["timeoutIoPollMs"] = engine.timeoutPolicy.ioPollMs;
    object["transcriptEnabled"] = engine.transcriptEnabled;
    object["transcriptPath"] = QString::fromStdString(engine.transcriptPath);

    QJsonArray arguments;
    for (const std::string& argument : engine.arguments) {
        arguments.append(QString::fromStdString(argument));
    }
    object["arguments"] = arguments;

    QJsonObject storedOptions;
    for (const auto& [name, value] : engine.storedOptionValues) {
        storedOptions[QString::fromStdString(name)] = QString::fromStdString(value);
    }
    object["storedOptionValues"] = storedOptions;
    return object;
}

core::Expected<EngineDefinition, std::string> fromJson(const QJsonObject& object) {
    EngineDefinition engine;
    engine.name = object["name"].toString().toStdString();
    engine.executablePath = object["executablePath"].toString().toStdString();
    engine.workingDirectory = object["workingDirectory"].toString().toStdString();
    engine.timeoutPolicy.startMs = object["timeoutStartMs"].toInt(1000);
    engine.timeoutPolicy.handshakeMs = object["timeoutHandshakeMs"].toInt(1000);
    engine.timeoutPolicy.readyMs = object["timeoutReadyMs"].toInt(1000);
    engine.timeoutPolicy.searchMs = object["timeoutSearchMs"].toInt(1000);
    engine.timeoutPolicy.quitMs = object["timeoutQuitMs"].toInt(1000);
    engine.timeoutPolicy.ioPollMs = object["timeoutIoPollMs"].toInt(50);
    engine.transcriptEnabled = object["transcriptEnabled"].toBool(false);
    engine.transcriptPath = object["transcriptPath"].toString().toStdString();

    const auto protocol = engineProtocolFromString(object["protocol"].toString().toStdString());
    if (!protocol.has_value()) {
        return std::string("Unknown engine protocol in registry JSON");
    }
    engine.protocol = *protocol;

    for (const QJsonValue& value : object["arguments"].toArray()) {
        engine.arguments.push_back(value.toString().toStdString());
    }

    const QJsonObject storedOptions = object["storedOptionValues"].toObject();
    for (auto it = storedOptions.begin(); it != storedOptions.end(); ++it) {
        engine.storedOptionValues[it.key().toStdString()] = it.value().toString().toStdString();
    }

    return engine;
}

}  // namespace

std::string engineProtocolToString(EngineProtocol protocol) {
    switch (protocol) {
    case EngineProtocol::Uci:
        return "uci";
    case EngineProtocol::Cecp:
        return "cecp";
    }

    return "uci";
}

std::optional<EngineProtocol> engineProtocolFromString(std::string_view text) {
    if (text == "uci") {
        return EngineProtocol::Uci;
    }
    if (text == "cecp") {
        return EngineProtocol::Cecp;
    }
    return std::nullopt;
}

std::string engineOptionTypeToString(EngineOptionType type) {
    switch (type) {
    case EngineOptionType::Spin:
        return "spin";
    case EngineOptionType::Check:
        return "check";
    case EngineOptionType::Combo:
        return "combo";
    case EngineOptionType::String:
        return "string";
    case EngineOptionType::Button:
        return "button";
    }

    return "string";
}

std::optional<EngineOptionType> engineOptionTypeFromString(std::string_view text) {
    if (text == "spin") {
        return EngineOptionType::Spin;
    }
    if (text == "check") {
        return EngineOptionType::Check;
    }
    if (text == "combo") {
        return EngineOptionType::Combo;
    }
    if (text == "string") {
        return EngineOptionType::String;
    }
    if (text == "button") {
        return EngineOptionType::Button;
    }
    return std::nullopt;
}

bool EngineRegistry::save(const std::vector<EngineDefinition>& engines, const std::string& path, std::string* errorMessage) {
    QJsonArray array;
    for (const EngineDefinition& engine : engines) {
        array.append(toJson(engine));
    }

    QFile file(QString::fromStdString(path));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errorMessage != nullptr) {
            *errorMessage = file.errorString().toStdString();
        }
        return false;
    }

    file.write(QJsonDocument(array).toJson(QJsonDocument::Indented));
    return true;
}

core::Expected<std::vector<EngineDefinition>, std::string> EngineRegistry::load(const std::string& path) {
    QFile file(QString::fromStdString(path));
    if (!file.open(QIODevice::ReadOnly)) {
        return file.errorString().toStdString();
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
        return std::string("Invalid engine registry JSON");
    }

    std::vector<EngineDefinition> engines;
    for (const QJsonValue& value : document.array()) {
        if (!value.isObject()) {
            return std::string("Engine registry entries must be JSON objects");
        }

        auto parsed = fromJson(value.toObject());
        if (!parsed.hasValue()) {
            return parsed.error();
        }
        engines.push_back(std::move(parsed.value()));
    }

    return engines;
}

}  // namespace tempo::engine
