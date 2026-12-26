#include "engine/engine.hpp"

#include <algorithm>
#include <memory>

#include "core/variant.hpp"
#include "engine/transcript_logger.hpp"

namespace tempo::engine {

ProcessEngineBase::EngineFailure::EngineFailure(EngineError error)
    : std::runtime_error(error.message), error_(std::move(error)) {}

const EngineError& ProcessEngineBase::EngineFailure::error() const {
    return error_;
}

ProcessEngineBase::ProcessEngineBase(EngineDefinition definition)
    : definition_(std::move(definition)) {
    process_.setProgram(QString::fromStdString(definition_.executablePath));
    QStringList arguments;
    for (const std::string& argument : definition_.arguments) {
        arguments.push_back(QString::fromStdString(argument));
    }
    process_.setArguments(arguments);
    if (!definition_.workingDirectory.empty()) {
        process_.setWorkingDirectory(QString::fromStdString(definition_.workingDirectory));
    }
    if (definition_.transcriptEnabled && !definition_.transcriptPath.empty()) {
        transcriptLogger_ = std::make_unique<TranscriptLogger>(definition_.transcriptPath);
    }
    currentBoard_ = tempo::core::standardRules().initialBoard();
}

ProcessEngineBase::~ProcessEngineBase() {
    forceKillIfRunning();
}

bool ProcessEngineBase::isRunning() const {
    return process_.state() != QProcess::NotRunning;
}

const EngineDefinition& ProcessEngineBase::definition() const {
    return definition_;
}

const std::vector<EngineOption>& ProcessEngineBase::advertisedOptions() const {
    return advertisedOptions_;
}

void ProcessEngineBase::quit() {
    if (!isRunning()) {
        return;
    }

    sendLine("quit");
    if (!process_.waitForFinished(timeouts().quitMs)) {
        process_.kill();
        process_.waitForFinished(timeouts().quitMs);
    }
}

void ProcessEngineBase::startProcess() {
    if (isRunning()) {
        return;
    }

    process_.start();
    if (!process_.waitForStarted(timeouts().startMs)) {
        fail(EngineErrorCode::LaunchFailed, "Failed to start engine process");
    }
}

void ProcessEngineBase::sendLine(const std::string& line) {
    if (transcriptLogger_ != nullptr) {
        transcriptLogger_->logOutgoing(line);
    }
    transcriptLineReceived.notify(">> " + line);
    process_.write(QByteArray::fromStdString(line + "\n"));
    process_.waitForBytesWritten(timeouts().ioPollMs);
}

std::string ProcessEngineBase::readLineOrThrow(int timeoutMs, EngineErrorCode timeoutCode, const std::string& timeoutMessage,
                                               const std::function<void()>& whileWaiting) {
    int waited = 0;
    while (waited < timeoutMs) {
        const int slice = std::min(timeouts().ioPollMs, timeoutMs - waited);
        if (std::optional<std::string> line = readLineWithin(slice)) {
            return *line;
        }
        waited += slice;
        if (whileWaiting) {
            whileWaiting();
        }
    }

    fail(timeoutCode, timeoutMessage);
    return {};
}

std::optional<std::string> ProcessEngineBase::readLineWithin(int timeoutMs) {
    std::string line;
    if (tryReadLine(line)) {
        return line;
    }
    if (process_.state() == QProcess::NotRunning) {
        flushStandardError();
        fail(EngineErrorCode::Crashed, "Engine process exited unexpectedly");
    }
    if (process_.waitForReadyRead(timeoutMs) && tryReadLine(line)) {
        return line;
    }
    flushStandardError();
    return std::nullopt;
}

bool ProcessEngineBase::tryReadLine(std::string& line) {
    stdoutBuffer_.append(process_.readAllStandardOutput());
    flushStandardError();

    const int newlineIndex = stdoutBuffer_.indexOf('\n');
    if (newlineIndex < 0) {
        return false;
    }

    QByteArray rawLine = stdoutBuffer_.left(newlineIndex);
    stdoutBuffer_.remove(0, newlineIndex + 1);
    if (!rawLine.isEmpty() && rawLine.endsWith('\r')) {
        rawLine.chop(1);
    }

    line = rawLine.toStdString();
    if (transcriptLogger_ != nullptr) {
        transcriptLogger_->logIncoming(line);
    }
    transcriptLineReceived.notify("<< " + line);
    return true;
}

void ProcessEngineBase::storePositionContext(const tempo::core::Board& board, const std::vector<tempo::core::Move>& history) {
    currentBoard_ = board;
    currentHistory_ = history;
}

const tempo::core::Board& ProcessEngineBase::currentBoard() const {
    if (!currentBoard_.has_value()) {
        throw std::logic_error("Engine position context is not set");
    }
    return *currentBoard_;
}

const std::vector<tempo::core::Move>& ProcessEngineBase::currentHistory() const {
    return currentHistory_;
}

void ProcessEngineBase::updateCurrentBoard(const tempo::core::Board& board) {
    currentBoard_ = board;
}

void ProcessEngineBase::setAdvertisedOptions(std::vector<EngineOption> options) {
    advertisedOptions_ = std::move(options);
    definition_.advertisedOptions = advertisedOptions_;
}

void ProcessEngineBase::setDetectedName(std::string name) {
    definition_.detectedName = std::move(name);
}

void ProcessEngineBase::setDetectedAuthor(std::string author) {
    definition_.detectedAuthor = std::move(author);
}

void ProcessEngineBase::fail(EngineErrorCode code, const std::string& message) const {
    EngineError error;
    error.code = code;
    error.engineName = definition_.name;
    error.message = message;
    error.transcriptPath = transcriptPath();
    throw EngineFailure(error);
}

void ProcessEngineBase::emitError(const EngineError& error) const {
    errorOccurred.notify(error);
}

std::string ProcessEngineBase::transcriptPath() const {
    return transcriptLogger_ != nullptr ? transcriptLogger_->path() : definition_.transcriptPath;
}

const TimeoutPolicy& ProcessEngineBase::timeouts() const {
    return definition_.timeoutPolicy;
}

QProcess& ProcessEngineBase::process() {
    return process_;
}

void ProcessEngineBase::flushStandardError() {
    stderrBuffer_.append(process_.readAllStandardError());
    while (true) {
        const int newlineIndex = stderrBuffer_.indexOf('\n');
        if (newlineIndex < 0) {
            break;
        }
        QByteArray rawLine = stderrBuffer_.left(newlineIndex);
        stderrBuffer_.remove(0, newlineIndex + 1);
        if (!rawLine.isEmpty() && rawLine.endsWith('\r')) {
            rawLine.chop(1);
        }
        const std::string line = rawLine.toStdString();
        if (transcriptLogger_ != nullptr) {
            transcriptLogger_->logStderr(line);
        }
        transcriptLineReceived.notify("!! " + line);
    }
}

void ProcessEngineBase::forceKillIfRunning() {
    if (!isRunning()) {
        return;
    }

    process_.kill();
    process_.waitForFinished(100);
}

}  // namespace tempo::engine
