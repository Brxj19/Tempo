#pragma once

#include <QWidget>

#include "tournament/tournament.hpp"

class QLabel;
class QListWidget;
class QTableWidget;

namespace tempo::gui {

/// The result of a match between two engines in one line.
[[nodiscard]] QString matchSummary(const tempo::tournament::TournamentSnapshot& snapshot);

class TournamentPanel : public QWidget {
    Q_OBJECT

public:
    explicit TournamentPanel(QWidget* parent = nullptr);

    void setSnapshot(const tempo::tournament::TournamentSnapshot& snapshot);

signals:
    void completedGameSelected(int index);

private:
    QWidget* content_ = nullptr;
    QLabel* emptyLabel_ = nullptr;
    QLabel* summaryLabel_ = nullptr;
    QLabel* sprtLabel_ = nullptr;
    QTableWidget* standingsTable_ = nullptr;
    QTableWidget* crosstableTable_ = nullptr;
    QListWidget* runningList_ = nullptr;
    QListWidget* completedList_ = nullptr;
};

}  // namespace tempo::gui
