#pragma once

#include <QWidget>

#include "gui/types.hpp"

class QTableWidget;
class QLabel;

namespace tempo::gui {

class EngineOutputPanel : public QWidget {
    Q_OBJECT

public:
    explicit EngineOutputPanel(QWidget* parent = nullptr);

    void clearLines();
    void setStatusMessage(const QString& message);
    void updateLine(const tempo::gui::EngineOutputLine& line);

private:
    void updatePlaceholderVisibility();
    [[nodiscard]] int rowForLine(const QString& source, int multiPv);

    QLabel* placeholderLabel_ = nullptr;
    QTableWidget* table_ = nullptr;
};

}  // namespace tempo::gui
