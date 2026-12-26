#pragma once

#include <QWidget>

#include "gui/types.hpp"

class QComboBox;
class QSpinBox;
class QTableWidget;
class QLabel;
class QPushButton;

namespace tempo::gui {

/// 950, "12k" or "4.5M", for numbers that change too fast to read in full.
[[nodiscard]] QString compactNumber(quint64 value);

/// What the engines think: one line per variation with its score, depth and moves. The counts that
/// belong to the whole search stand above the lines.
class EngineOutputPanel : public QWidget {
    Q_OBJECT

public:
    explicit EngineOutputPanel(QWidget* parent = nullptr);

    void clearLines();
    void setStatusMessage(const QString& message);
    void updateLine(const tempo::gui::EngineOutputLine& line);
    void setActionButton(const QString& text);
    /// Choices for a running analysis. They stand above the lines until it ends.
    void showAnalysisChoices(const QStringList& engines, int engine, int lines);
    void hideAnalysisChoices();

signals:
    void actionRequested();
    void analysisChanged(int engine, int lines);

private:
    void updatePlaceholderVisibility();
    void updateEngineColumn();
    [[nodiscard]] int rowForLine(const QString& source, int multiPv);

    QWidget* choices_ = nullptr;
    QComboBox* engineBox_ = nullptr;
    QSpinBox* linesSpin_ = nullptr;
    QLabel* placeholderLabel_ = nullptr;
    QLabel* searchLabel_ = nullptr;
    QPushButton* actionButton_ = nullptr;
    QTableWidget* table_ = nullptr;
};

}  // namespace tempo::gui
