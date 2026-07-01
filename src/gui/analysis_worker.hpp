#pragma once

#include <memory>

#include <QObject>

#include "engine/engine.hpp"
#include "gui/types.hpp"

namespace tempo::gui {

class AnalysisWorker : public QObject {
    Q_OBJECT

public:
    explicit AnalysisWorker(QObject* parent = nullptr);

signals:
    void engineOutputUpdated(const tempo::gui::EngineOutputLine& line);
    void engineTranscriptLine(const QString& line);
    void statusMessage(const QString& message);

public slots:
    void startAnalysis(const tempo::gui::AnalysisStartRequest& request);
    void setPosition(const tempo::gui::AnalysisPositionRequest& request);
    void stopAnalysis();

private slots:
    void runIteration();

private:
    void connectEngineSignals();
    void resetEngine();

    std::unique_ptr<tempo::engine::Engine> engine_;
    tempo::engine::EngineDefinition definition_;
    tempo::core::Board position_;
    std::vector<tempo::core::Move> history_;
    int multiPv_ = 3;
    bool active_ = false;
    bool busy_ = false;
    bool hasPosition_ = false;
    bool pendingRun_ = false;
};

}  // namespace tempo::gui
