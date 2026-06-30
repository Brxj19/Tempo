#include "engine/option.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace tempo::engine {
namespace {

QJsonObject toJson(const EngineDefinition& engine) {
    QJsonObject object;
    object["name"] = QString::fromStdString(engine.name);
    object["detectedName"] = QString::fromStdString(engine.detectedName);
    object["detectedAuthor"] = QString::fromStdString(engine.detectedAuthor);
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

    QJsonArray advertisedOptions;
    for (const EngineOption& option : engine.advertisedOptions) {
        QJsonObject optionObject;
        optionObject["name"] = QString::fromStdString(option.name);
        optionObject["type"] = QString::fromStdString(engineOptionTypeToString(option.type));
        optionObject["defaultValue"] = QString::fromStdString(option.defaultValue);
        if (option.minValue.has_value()) {
            optionObject["minValue"] = *option.minValue;
        }
        if (option.maxValue.has_value()) {
            optionObject["maxValue"] = *option.maxValue;
        }

        QJsonArray comboValues;
        for (const std::string& value : option.comboValues) {
            comboValues.append(QString::fromStdString(value));
        }
        optionObject["comboValues"] = comboValues;
        advertisedOptions.append(optionObject);
    }
    object["advertisedOptions"] = advertisedOptions;

    QJsonObject storedOptions;
    for (const auto& [name, value] : engine.storedOptionValues) {
        storedOptions[QString::fromStdString(name)] = QString::fromStdString(value);
    }
    object["storedOptionValues"] = storedOptions;
    return object;
}

core::Expected<EngineDefinition, std::string> fromJson(const QJsonObject& object) {
    EngineDefinition engine;
    const TimeoutPolicy defaultTimeouts;
    engine.name = object["name"].toString().toStdString();
    engine.detectedName = object["detectedName"].toString().toStdString();
    engine.detectedAuthor = object["detectedAuthor"].toString().toStdString();
    engine.executablePath = object["executablePath"].toString().toStdString();
    engine.workingDirectory = object["workingDirectory"].toString().toStdString();
    engine.timeoutPolicy.startMs = object["timeoutStartMs"].toInt(defaultTimeouts.startMs);
    engine.timeoutPolicy.handshakeMs = object["timeoutHandshakeMs"].toInt(defaultTimeouts.handshakeMs);
    engine.timeoutPolicy.readyMs = object["timeoutReadyMs"].toInt(defaultTimeouts.readyMs);
    engine.timeoutPolicy.searchMs = object["timeoutSearchMs"].toInt(defaultTimeouts.searchMs);
    engine.timeoutPolicy.quitMs = object["timeoutQuitMs"].toInt(defaultTimeouts.quitMs);
    engine.timeoutPolicy.ioPollMs = object["timeoutIoPollMs"].toInt(defaultTimeouts.ioPollMs);
    if (engine.timeoutPolicy.searchMs <= 1000) {
        engine.timeoutPolicy.searchMs = defaultTimeouts.searchMs;
    }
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

    for (const QJsonValue& value : object["advertisedOptions"].toArray()) {
        if (!value.isObject()) {
            return std::string("Advertised engine options must be JSON objects");
        }

        const QJsonObject optionObject = value.toObject();
        EngineOption option;
        option.name = optionObject["name"].toString().toStdString();
        const auto type = engineOptionTypeFromString(optionObject["type"].toString().toStdString());
        if (!type.has_value()) {
            return std::string("Unknown engine option type in registry JSON");
        }
        option.type = *type;
        option.defaultValue = optionObject["defaultValue"].toString().toStdString();
        if (optionObject.contains("minValue")) {
            option.minValue = optionObject["minValue"].toInt();
        }
        if (optionObject.contains("maxValue")) {
            option.maxValue = optionObject["maxValue"].toInt();
        }
        for (const QJsonValue& comboValue : optionObject["comboValues"].toArray()) {
            option.comboValues.push_back(comboValue.toString().toStdString());
        }
        engine.advertisedOptions.push_back(std::move(option));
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

    const QFileInfo fileInfo(QString::fromStdString(path));
    if (!fileInfo.dir().exists() && !QDir{}.mkpath(fileInfo.dir().path())) {
        if (errorMessage != nullptr) {
            *errorMessage = "Failed to create engine registry directory";
        }
        return false;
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
