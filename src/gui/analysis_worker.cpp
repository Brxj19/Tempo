#include "gui/analysis_worker.hpp"

#include <algorithm>

#include <QTimer>

#include "core/variant.hpp"
#include "gui/engine_support.hpp"

namespace tempo::gui {
namespace {

constexpr int kAnalysisMoveTimeMs = 1200;

}  // namespace

AnalysisWorker::AnalysisWorker(QObject* parent)
    : QObject(parent),
      position_(tempo::core::standardRules().initialBoard()) {}

void AnalysisWorker::startAnalysis(const tempo::gui::AnalysisStartRequest& request) {
    stopAnalysis();

    definition_ = request.engine;
    multiPv_ = std::max(1, request.multiPv);
    engine_ = createEngineInstance(definition_);
    connectEngineSignals();

    engine_->start();
    if (!engine_->isRunning()) {
        resetEngine();
        return;
    }

    if (definition_.protocol == tempo::engine::EngineProtocol::Uci) {
        engine_->setOption("UCI_Chess960", position_.isChess960() ? "true" : "false");
    }
    engine_->setOption("MultiPV", std::to_string(multiPv_));
    for (const auto& [name, value] : definition_.storedOptionValues) {
        engine_->setOption(name, value);
    }
    engine_->newGame();
    active_ = true;
    pendingRun_ = hasPosition_;
    if (pendingRun_) {
        QTimer::singleShot(0, this, &AnalysisWorker::runIteration);
    }
}

void AnalysisWorker::setPosition(const tempo::gui::AnalysisPositionRequest& request) {
    position_ = request.board;
    history_ = request.history;
    hasPosition_ = true;
    pendingRun_ = true;
    if (active_ && !busy_) {
        QTimer::singleShot(0, this, &AnalysisWorker::runIteration);
    }
}

void AnalysisWorker::stopAnalysis() {
    active_ = false;
    pendingRun_ = false;
    busy_ = false;
    resetEngine();
}

void AnalysisWorker::runIteration() {
    if (!active_ || !hasPosition_ || busy_ || engine_ == nullptr || !engine_->isRunning()) {
        return;
    }

    busy_ = true;
    pendingRun_ = false;
    if (definition_.protocol == tempo::engine::EngineProtocol::Uci) {
        engine_->setOption("UCI_Chess960", position_.isChess960() ? "true" : "false");
    }
    engine_->setPosition(position_, history_);

    tempo::engine::SearchLimits limits;
    limits.moveTimeMs = kAnalysisMoveTimeMs;
    engine_->go(limits);

    busy_ = false;
    if (!active_) {
        return;
    }

    if (pendingRun_) {
        QTimer::singleShot(0, this, &AnalysisWorker::runIteration);
    }
}

void AnalysisWorker::connectEngineSignals() {
    if (engine_ == nullptr) {
        return;
    }

    engine_->infoReceived.connect([this](const tempo::engine::SearchInfo& info) {
        const QString source = definition_.name.empty()
            ? QString::fromStdString(
                definition_.detectedName.empty() ? "Analysis" : definition_.detectedName)
            : QString::fromStdString(definition_.name);
        emit engineOutputUpdated(makeEngineOutputLine(source, true, position_, info));
    });
    engine_->errorOccurred.connect([this](const tempo::engine::EngineError& error) {
        emit statusMessage(QString::fromStdString(error.message));
        active_ = false;
        resetEngine();
    });
    engine_->transcriptLineReceived.connect([this](const std::string& line) {
        const QString source = definition_.name.empty()
            ? QString::fromStdString(
                definition_.detectedName.empty() ? "Analysis" : definition_.detectedName)
            : QString::fromStdString(definition_.name);
        emit engineTranscriptLine(QStringLiteral("[Analysis/%1] %2")
            .arg(source, QString::fromStdString(line)));
    });
}

void AnalysisWorker::resetEngine() {
    if (engine_ != nullptr) {
        engine_->quit();
        engine_.reset();
    }
}

}  // namespace tempo::gui
