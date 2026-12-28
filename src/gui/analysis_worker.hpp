#pragma once

#include <atomic>
#include <memory>

#include <QObject>

#include "engine/engine.hpp"
#include "gui/types.hpp"

namespace tempo::gui {

class AnalysisWorker : public QObject {
    Q_OBJECT

public:
    explicit AnalysisWorker(QObject* parent = nullptr);

    /// Ends the search that runs, if any, and gives the number for the next one. For any thread.
    quint64 beginNextSearch();

signals:
    void engineOutputUpdated(const tempo::gui::EngineOutputLine& line);
    void engineTranscriptLine(const QString& line);
    void errorMessage(const QString& message);
    /// Some engines can only show their best line. Known once the engine runs.
    void severalLinesPossible(bool possible);

public slots:
    void startAnalysis(const tempo::gui::AnalysisStartRequest& request);
    void setPosition(const tempo::gui::AnalysisPositionRequest& request);
    void stopAnalysis();

private:
    void search();
    /// The engine can't be deleted inside its own callback, so failures are handled after each call.
    [[nodiscard]] bool stoppedByError();
    [[nodiscard]] QString engineName() const;
    void connectEngineSignals();
    void resetEngine();

    std::unique_ptr<tempo::engine::Engine> engine_;
    tempo::engine::EngineDefinition definition_;
    tempo::core::Board position_;
    std::vector<tempo::core::Move> history_;
    int multiPv_ = 3;
    std::atomic<quint64> newestSearchId_{0};
    quint64 searchId_ = 0;
    bool active_ = false;
    bool failed_ = false;
};

}  // namespace tempo::gui
