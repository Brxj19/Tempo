#include "gui/game_worker.hpp"

#include <QFile>
#include <QTextStream>

#include "gui/engine_support.hpp"
#include "pgn/pgn.hpp"

namespace tempo::gui {

GameWorker::GameWorker(QObject* parent)
    : QObject(parent) {
    tickTimer_ = new QTimer(this);
    tickTimer_->setInterval(100);
    connect(tickTimer_, &QTimer::timeout, this, &GameWorker::onTick);
    connectSignals();
}

void GameWorker::startGame(const tempo::gui::GameStartRequest& request) {
    currentRequest_ = request;
    resetGame(request.adjudication);
    game_.start(request.white, request.black, request.timeControl, request.startPosition);
    tickTimer_->start();
    emitState();
    QTimer::singleShot(0, this, &GameWorker::processEngineTurnIfNeeded);
}

void GameWorker::submitHumanMove(const tempo::core::Move& move) {
    game_.submitHumanMove(move);
    emitState();
    QTimer::singleShot(0, this, &GameWorker::processEngineTurnIfNeeded);
}

void GameWorker::resign(tempo::core::Color side) {
    game_.resign(side);
    emitState();
}

void GameWorker::stopGame() {
    tickTimer_->stop();
    game_.stop();
    emitState();
}

void GameWorker::exportPgn(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        emit statusMessage("Could not open the PGN file for writing.");
        return;
    }

    tempo::pgn::WriteOptions options;
    options.includeAnnotations = true;
    options.includeTimeAnnotations = false;
    QTextStream stream(&file);
    stream << QString::fromStdString(tempo::pgn::write(game_, options));
    emit pgnExported(path);
}

void GameWorker::onTick() {
    game_.tick();
    emitState();
}

void GameWorker::processEngineTurnIfNeeded() {
    if (!game_.isRunning() || !game_.isEngineTurn() ||
        game_.result().outcome != tempo::match::GameOutcome::Ongoing) {
        return;
    }

    game_.processEngineTurn();
    emitState();
    if (game_.isEngineTurn()) {
        QTimer::singleShot(0, this, &GameWorker::processEngineTurnIfNeeded);
    }
}

void GameWorker::connectSignals() {
    game_.positionChanged.connect([this](const tempo::match::GameSnapshot&) {
        emitState();
    });
    game_.finished.connect([this](const tempo::match::GameResult& result) {
        tickTimer_->stop();
        emit statusMessage(QString::fromStdString(result.reason));
        emitState();
    });
    game_.errorOccurred.connect([this](const tempo::match::GameError& error) {
        emit statusMessage(QString::fromStdString(error.message));
    });
    game_.searchInfoUpdated.connect([this](const tempo::match::EngineSearchUpdate& update) {
        const QString source = QString::fromStdString(
            update.side == tempo::core::Color::White ? game_.whitePlayer().name : game_.blackPlayer().name);
        emit engineOutputUpdated(makeEngineOutputLine(source, false, update.position, update.info));
    });
    game_.transcriptUpdated.connect([this](const tempo::match::EngineTranscriptUpdate& update) {
        const QString side = update.side == tempo::core::Color::White ? "White" : "Black";
        emit engineTranscriptLine(QStringLiteral("[%1/%2] %3")
            .arg(side,
                 QString::fromStdString(update.engineName.empty() ? std::string("Engine") : update.engineName),
                 QString::fromStdString(update.line)));
    });
}

void GameWorker::emitState() {
    tempo::gui::GameStateUpdate update;
    update.snapshot = game_.snapshot();
    update.interactive = game_.isRunning() &&
        game_.result().outcome == tempo::match::GameOutcome::Ongoing &&
        game_.isHumanTurn();
    update.engineTurn = game_.isEngineTurn();
    if (update.interactive) {
        update.legalMoves = game_.legalMoves();
    }
    emit stateUpdated(update);
}

void GameWorker::resetGame(const tempo::match::AdjudicationConfig& adjudication) {
    tickTimer_->stop();
    game_ = tempo::match::Game(adjudication);
    connectSignals();
}

}  // namespace tempo::gui
