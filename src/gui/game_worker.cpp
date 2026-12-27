#include "gui/game_worker.hpp"

#include "gui/engine_support.hpp"

namespace tempo::gui {

using tempo::match::Interruption;

GameWorker::GameWorker(QObject* parent)
    : QObject(parent) {
    tickTimer_ = new QTimer(this);
    tickTimer_->setInterval(100);
    connect(tickTimer_, &QTimer::timeout, this, &GameWorker::onTick);
    connectSignals();
}

quint64 GameWorker::beginNextGame() {
    interruption_ = Interruption::None;
    const quint64 id = ++newestGameId_;
    QMetaObject::invokeMethod(this, &GameWorker::applyInterruption, Qt::QueuedConnection);
    return id;
}

void GameWorker::requestStop() {
    interrupt(Interruption::Stop);
}

void GameWorker::requestResignation(tempo::core::Color side) {
    interrupt(side == tempo::core::Color::White ? Interruption::WhiteResigns : Interruption::BlackResigns);
}

void GameWorker::interrupt(Interruption interruption) {
    interruption_ = interruption;
    // For the time when no engine thinks. While one thinks, the game asks for the interruption itself.
    QMetaObject::invokeMethod(this, &GameWorker::applyInterruption, Qt::QueuedConnection);
}

Interruption GameWorker::currentInterruption() const {
    return gameId_ == newestGameId_ ? interruption_.load() : Interruption::Stop;
}

void GameWorker::applyInterruption() {
    game_.endIfInterrupted();
}

void GameWorker::startGame(const tempo::gui::GameStartRequest& request) {
    if (request.id != newestGameId_) {
        return;
    }
    resetGame(request.adjudication);
    gameId_ = request.id;
    tickTimer_->start();
    game_.start(request.white, request.black, request.timeControl, request.startPosition);
    emitState();
    QTimer::singleShot(0, this, &GameWorker::processEngineTurnIfNeeded);
}

void GameWorker::submitHumanMove(const tempo::core::Move& move) {
    game_.submitHumanMove(move);
    emitState();
    QTimer::singleShot(0, this, &GameWorker::processEngineTurnIfNeeded);
}

void GameWorker::takeBack() {
    game_.takeBack();
}

void GameWorker::onTick() {
    // Only ends the game when the time is up. The window counts the seconds itself.
    game_.tick();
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
        emit errorMessage(QString::fromStdString(error.message));
    });
    game_.searchInfoUpdated.connect([this](const tempo::match::EngineSearchUpdate& update) {
        const QString source = QString::fromStdString(
            update.side == tempo::core::Color::White ? game_.whitePlayer().name : game_.blackPlayer().name);
        EngineOutputLine line = makeEngineOutputLine(source, false, update.position, update.info);
        line.searchId = gameId_;
        emit engineOutputUpdated(line);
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
    update.gameId = gameId_;
    update.snapshot = game_.snapshot();
    update.interactive = game_.isRunning() &&
        game_.result().outcome == tempo::match::GameOutcome::Ongoing &&
        game_.isHumanTurn();
    update.engineTurn = game_.isEngineTurn();
    update.canTakeBack = game_.canTakeBack();
    if (update.interactive) {
        update.legalMoves = game_.legalMoves();
    }
    emit stateUpdated(update);
}

void GameWorker::resetGame(const tempo::match::AdjudicationConfig& adjudication) {
    tickTimer_->stop();
    game_ = tempo::match::Game(adjudication);
    game_.setInterruption([this] { return currentInterruption(); });
    connectSignals();
}

}  // namespace tempo::gui
