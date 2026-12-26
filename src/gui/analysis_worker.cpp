#include "gui/analysis_worker.hpp"

#include <algorithm>

#include "core/variant.hpp"
#include "gui/engine_support.hpp"

namespace tempo::gui {
namespace {

// Older engines have no search without an end.
constexpr int kCecpMoveTimeMs = 5000;

}  // namespace

AnalysisWorker::AnalysisWorker(QObject* parent)
    : QObject(parent),
      position_(tempo::core::standardRules().initialBoard()) {}

quint64 AnalysisWorker::beginNextSearch() {
    return ++newestSearchId_;
}

void AnalysisWorker::startAnalysis(const tempo::gui::AnalysisStartRequest& request) {
    stopAnalysis();

    definition_ = request.engine;
    multiPv_ = std::max(1, request.multiPv);
    failed_ = false;
    engine_ = createEngineInstance(definition_);
    connectEngineSignals();

    engine_->start();
    if (stoppedByError()) {
        return;
    }
    engine_->setOption("MultiPV", std::to_string(multiPv_));
    for (const auto& [name, value] : definition_.storedOptionValues) {
        if (name != "MultiPV") {
            engine_->setOption(name, value);
        }
    }
    engine_->newGame();
    active_ = !stoppedByError();
}

void AnalysisWorker::setPosition(const tempo::gui::AnalysisPositionRequest& request) {
    position_ = request.board;
    history_ = request.history;
    searchId_ = request.id;
    if (active_ && searchId_ == newestSearchId_) {
        search();
    }
}

void AnalysisWorker::stopAnalysis() {
    active_ = false;
    resetEngine();
}

void AnalysisWorker::search() {
    if (definition_.protocol == tempo::engine::EngineProtocol::Uci) {
        engine_->setOption("UCI_Chess960", position_.isChess960() ? "true" : "false");
    }
    engine_->setPosition(position_, history_);
    if (stoppedByError()) {
        return;
    }

    tempo::engine::SearchLimits limits;
    if (definition_.protocol == tempo::engine::EngineProtocol::Uci) {
        limits.infinite = true;
    } else {
        limits.moveTimeMs = kCecpMoveTimeMs;
    }
    limits.stopRequested = [this] { return searchId_ != newestSearchId_; };
    engine_->go(limits);
    static_cast<void>(stoppedByError());
}

bool AnalysisWorker::stoppedByError() {
    if (!failed_ && engine_ != nullptr && engine_->isRunning()) {
        return false;
    }
    stopAnalysis();
    return true;
}

QString AnalysisWorker::engineName() const {
    if (!definition_.name.empty()) {
        return QString::fromStdString(definition_.name);
    }
    return definition_.detectedName.empty()
        ? QStringLiteral("Analysis")
        : QString::fromStdString(definition_.detectedName);
}

void AnalysisWorker::connectEngineSignals() {
    engine_->infoReceived.connect([this](const tempo::engine::SearchInfo& info) {
        EngineOutputLine line = makeEngineOutputLine(engineName(), true, position_, info);
        line.searchId = searchId_;
        emit engineOutputUpdated(line);
    });
    engine_->errorOccurred.connect([this](const tempo::engine::EngineError& error) {
        failed_ = true;
        emit errorMessage(QString::fromStdString(error.message));
    });
    engine_->transcriptLineReceived.connect([this](const std::string& line) {
        emit engineTranscriptLine(QStringLiteral("[Analysis/%1] %2")
            .arg(engineName(), QString::fromStdString(line)));
    });
}

void AnalysisWorker::resetEngine() {
    if (engine_ != nullptr) {
        engine_->quit();
        engine_.reset();
    }
}

}  // namespace tempo::gui
