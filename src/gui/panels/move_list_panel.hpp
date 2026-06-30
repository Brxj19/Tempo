#pragma once

#include <vector>

#include <QWidget>

#include "match/game.hpp"

class QLabel;
class QPushButton;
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
    void newGameRequested();

private:
    void updateEmptyState(bool empty);

    bool syncingSelection_ = false;
    QLabel* emptyLabel_ = nullptr;
    QPushButton* emptyActionButton_ = nullptr;
    QTableWidget* table_ = nullptr;
};

}  // namespace tempo::gui
