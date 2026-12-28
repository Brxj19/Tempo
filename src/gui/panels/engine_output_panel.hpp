#pragma once

#include <QFrame>
#include <QTimer>

#include "core/board.hpp"
#include "gui/types.hpp"

class QComboBox;
class QSpinBox;
class QLabel;
class QPushButton;
class QToolButton;

namespace tempo::gui {

class ChessLabel;
class EngineLines;
class ToggleSwitch;

/// What the engines think. An analysis answers in plain words first: who is better and what to play.
/// Below are the best lines, each with its score. The engines of a game have only their lines.
class EngineOutputPanel : public QFrame {
    Q_OBJECT

public:
    explicit EngineOutputPanel(QWidget* parent = nullptr);

    void clearLines();
    void setStatusMessage(const QString& message);
    void updateLine(const tempo::gui::EngineOutputLine& line);
    void setActionButton(const QString& text);
    /// The switch is there while an analysis runs or could start.
    void setAnalysisAvailable(bool available);
    /// Starts to show an analysis, with its choices behind the details button.
    void beginAnalysis(const QStringList& engines, int engine, int lines);
    void endAnalysis();
    /// The position that the next lines are about. For a threat it is the one after a pass.
    void setAnalysedPosition(const tempo::core::Board& board, bool threat);
    void setThreatAvailable(bool available);
    /// Some engines can only show their best line.
    void setSeveralLinesPossible(bool possible);
    void setDetailsVisible(bool visible);
    /// A tip under the answer of an analysis, or nothing.
    void setHint(const QString& hint);

signals:
    void actionRequested();
    void analysisChanged(int engine, int lines);
    void analysisToggled(bool on);
    void threatToggled(bool on);
    void detailsToggled(bool on);

private:
    void updateVisibility();
    void updateSummary(const tempo::gui::EngineOutputLine& line);

    ToggleSwitch* switch_ = nullptr;
    QWidget* header_ = nullptr;
    QLabel* scoreLabel_ = nullptr;
    QLabel* engineLabel_ = nullptr;
    QLabel* depthLabel_ = nullptr;
    QToolButton* threatButton_ = nullptr;
    QToolButton* detailsButton_ = nullptr;
    QWidget* summary_ = nullptr;
    ChessLabel* bestMoveLabel_ = nullptr;
    QLabel* hintLabel_ = nullptr;
    /// Most engines answer at once, so the old words stay for a moment instead of a flash.
    QTimer thinkingTimer_;
    tempo::core::Board analysedBoard_;
    bool analysisAvailable_ = false;
    bool analysing_ = false;
    bool threat_ = false;
    QWidget* choices_ = nullptr;
    QComboBox* engineBox_ = nullptr;
    QSpinBox* linesSpin_ = nullptr;
    ChessLabel* placeholderLabel_ = nullptr;
    QPushButton* actionButton_ = nullptr;
    EngineLines* lines_ = nullptr;
};

}  // namespace tempo::gui
