#pragma once

#include <QWidget>

#include "tournament/tournament.hpp"

class QLabel;
class QListWidget;
class QTableWidget;
class QStackedWidget;

namespace tempo::gui {

class TournamentPanel : public QWidget {
    Q_OBJECT

public:
    explicit TournamentPanel(QWidget* parent = nullptr);

    void setSnapshot(const tempo::tournament::TournamentSnapshot& snapshot);

signals:
    void completedGameSelected(int index);

private:
    QLabel* emptyLabel_ = nullptr;
    QLabel* summaryLabel_ = nullptr;
    QLabel* sprtLabel_ = nullptr;
    QTableWidget* standingsTable_ = nullptr;
    QTableWidget* crosstableTable_ = nullptr;
    QListWidget* runningList_ = nullptr;
    QListWidget* completedList_ = nullptr;
};

}  // namespace tempo::gui
