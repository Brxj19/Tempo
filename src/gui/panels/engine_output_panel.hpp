#pragma once

#include <QTimer>
#include <QWidget>

#include "core/board.hpp"
#include "gui/types.hpp"

class QComboBox;
class QSpinBox;
class QTableWidget;
class QLabel;
class QPushButton;
class QToolButton;

namespace tempo::gui {

class ToggleSwitch;

/// 950, "12k" or "4.5M", for numbers that change too fast to read in full.
[[nodiscard]] QString compactNumber(quint64 value);

/// What the engines think. An analysis answers in plain words first: who is better and what to play.
/// Its details, and the engines of a game, are a table with one line per variation: score, depth and
/// moves. The counts that belong to the whole search stand above the lines.
class EngineOutputPanel : public QWidget {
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
    void updateEngineColumn();
    [[nodiscard]] int rowForLine(const QString& source, int multiPv);

    ToggleSwitch* switch_ = nullptr;
    QWidget* header_ = nullptr;
    QLabel* scoreLabel_ = nullptr;
    QLabel* engineLabel_ = nullptr;
    QToolButton* threatButton_ = nullptr;
    QToolButton* detailsButton_ = nullptr;
    QWidget* summary_ = nullptr;
    QLabel* verdictLabel_ = nullptr;
    QLabel* bestMoveLabel_ = nullptr;
    QLabel* lineLabel_ = nullptr;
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
    QLabel* placeholderLabel_ = nullptr;
    QLabel* searchLabel_ = nullptr;
    QPushButton* actionButton_ = nullptr;
    QTableWidget* table_ = nullptr;
};

}  // namespace tempo::gui
