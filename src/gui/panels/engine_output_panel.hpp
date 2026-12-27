#pragma once

#include <QWidget>

#include "gui/types.hpp"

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

signals:
    void actionRequested();

private:
    void updatePlaceholderVisibility();
    void updateEngineColumn();
    [[nodiscard]] int rowForLine(const QString& source, int multiPv);

    QLabel* placeholderLabel_ = nullptr;
    QLabel* searchLabel_ = nullptr;
    QPushButton* actionButton_ = nullptr;
    QTableWidget* table_ = nullptr;
};

}  // namespace tempo::gui
