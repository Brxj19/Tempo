#pragma once

#include <vector>

#include <QWidget>

#include "match/game.hpp"

class QTableWidget;

namespace tempo::gui {

class MoveListPanel : public QWidget {
    Q_OBJECT

public:
    explicit MoveListPanel(QWidget* parent = nullptr);

    void setMoves(const std::vector<tempo::match::MoveRecord>& moves);
    void setCurrentPly(int ply);

signals:
    void plySelected(int ply);

private:
    QTableWidget* table_ = nullptr;
};

}  // namespace tempo::gui
