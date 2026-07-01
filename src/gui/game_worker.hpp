#pragma once

#include <QObject>
#include <QTimer>

#include "gui/types.hpp"
#include "match/game.hpp"

class QFile;

namespace tempo::gui {

class GameWorker : public QObject {
    Q_OBJECT

public:
    explicit GameWorker(QObject* parent = nullptr);

signals:
    void stateUpdated(const tempo::gui::GameStateUpdate& update);
    void engineOutputUpdated(const tempo::gui::EngineOutputLine& line);
    void engineTranscriptLine(const QString& line);
    void statusMessage(const QString& message);
    void pgnExported(const QString& path);

public slots:
    void startGame(const tempo::gui::GameStartRequest& request);
    void submitHumanMove(const tempo::core::Move& move);
    void resign(tempo::core::Color side);
    void stopGame();
    void exportPgn(const QString& path);

private slots:
    void onTick();
    void processEngineTurnIfNeeded();

private:
    void connectSignals();
    void emitState();
    void resetGame(const tempo::match::AdjudicationConfig& adjudication);

    tempo::match::Game game_;
    tempo::gui::GameStartRequest currentRequest_;
    QTimer* tickTimer_ = nullptr;
};

}  // namespace tempo::gui
