#pragma once

#include <QWidget>

#include "gui/types.hpp"

class QTableWidget;

namespace tempo::gui {

class EngineOutputPanel : public QWidget {
    Q_OBJECT

public:
    explicit EngineOutputPanel(QWidget* parent = nullptr);

    void clearLines();
    void updateLine(const tempo::gui::EngineOutputLine& line);

private:
    [[nodiscard]] int rowForLine(const QString& source, int multiPv);

    QTableWidget* table_ = nullptr;
};

}  // namespace tempo::gui
