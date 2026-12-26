#pragma once

#include <atomic>

#include <QObject>
#include <QTimer>

#include "gui/types.hpp"

namespace tempo::gui {

/// Runs the game in its own thread, because an engine that thinks blocks it.
class GameWorker : public QObject {
    Q_OBJECT

public:
    explicit GameWorker(QObject* parent = nullptr);

    // The next three work from any thread and also while an engine thinks.

    /// Ends the game that runs, if any, and gives the number for the next one.
    quint64 beginNextGame();
    void requestStop();
    void requestResignation(tempo::core::Color side);

signals:
    void stateUpdated(const tempo::gui::GameStateUpdate& update);
    void engineOutputUpdated(const tempo::gui::EngineOutputLine& line);
    void engineTranscriptLine(const QString& line);
    void statusMessage(const QString& message);
    void errorMessage(const QString& message);

public slots:
    void startGame(const tempo::gui::GameStartRequest& request);
    void submitHumanMove(const tempo::core::Move& move);
    void takeBack();

private slots:
    void onTick();
    void processEngineTurnIfNeeded();

private:
    void interrupt(tempo::match::Interruption interruption);
    [[nodiscard]] tempo::match::Interruption currentInterruption() const;
    void applyInterruption();
    void connectSignals();
    void emitState();
    void resetGame(const tempo::match::AdjudicationConfig& adjudication);

    std::atomic<quint64> newestGameId_{0};
    std::atomic<tempo::match::Interruption> interruption_{tempo::match::Interruption::None};
    quint64 gameId_ = 0;
    tempo::match::Game game_;
    QTimer* tickTimer_ = nullptr;
};

}  // namespace tempo::gui
