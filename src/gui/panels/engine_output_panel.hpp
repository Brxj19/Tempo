#pragma once

#include <QWidget>

#include "core/types.hpp"
#include "gui/types.hpp"

class QTableWidget;
class QLabel;
class QPushButton;
class QProgressBar;

namespace tempo::gui {

class EngineOutputPanel : public QWidget {
    Q_OBJECT

public:
    explicit EngineOutputPanel(QWidget* parent = nullptr);

    void clearLines();
    void setStatusMessage(const QString& message);
    void updateLine(const tempo::gui::EngineOutputLine& line);
    void setBusy(bool busy, const QString& message);
    void setActionButton(const QString& text);
    void setEvalBarVisible(bool visible);
    void setEvaluation(const QString& score, tempo::core::Color sideToMove);
    void clearEvaluation();

signals:
    void actionRequested();

private:
    void updatePlaceholderVisibility();
    [[nodiscard]] int rowForLine(const QString& source, int multiPv);
    [[nodiscard]] static double normalizedEvaluation(const QString& score, tempo::core::Color sideToMove);

    QLabel* placeholderLabel_ = nullptr;
    QPushButton* actionButton_ = nullptr;
    QProgressBar* busyIndicator_ = nullptr;
    QProgressBar* evalBar_ = nullptr;
    QLabel* evalLabel_ = nullptr;
    QTableWidget* table_ = nullptr;
    bool busy_ = false;
};

}  // namespace tempo::gui
