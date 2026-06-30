#include "gui/panels/tournament_panel.hpp"

#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QTableWidget>
#include <QVBoxLayout>

namespace tempo::gui {

TournamentPanel::TournamentPanel(QWidget* parent)
    : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(8);

    emptyLabel_ = new QLabel("No tournament running.", this);
    emptyLabel_->setProperty("tempoRole", "secondary");
    emptyLabel_->setWordWrap(true);
    summaryLabel_ = new QLabel(this);
    summaryLabel_->setProperty("tempoRole", "chip");
    sprtLabel_ = new QLabel(this);
    sprtLabel_->setProperty("tempoRole", "secondary");
    standingsTable_ = new QTableWidget(this);
    standingsTable_->setColumnCount(6);
    standingsTable_->setHorizontalHeaderLabels({"Engine", "Pts", "Games", "W", "D", "L"});
    standingsTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    standingsTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    standingsTable_->setAlternatingRowColors(true);

    crosstableTable_ = new QTableWidget(this);
    crosstableTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    crosstableTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    crosstableTable_->setAlternatingRowColors(true);

    runningList_ = new QListWidget(this);
    completedList_ = new QListWidget(this);

    layout->addWidget(emptyLabel_);
    layout->addWidget(summaryLabel_);
    layout->addWidget(sprtLabel_);
    layout->addWidget(new QLabel("Standings", this));
    layout->addWidget(standingsTable_);
    layout->addWidget(new QLabel("Crosstable", this));
    layout->addWidget(crosstableTable_);
    layout->addWidget(new QLabel("Running Games", this));
    layout->addWidget(runningList_);
    layout->addWidget(new QLabel("Completed Games", this));
    layout->addWidget(completedList_);

    connect(completedList_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row >= 0) {
            emit completedGameSelected(row);
        }
    });

    summaryLabel_->hide();
    sprtLabel_->hide();
    standingsTable_->hide();
    crosstableTable_->hide();
    runningList_->hide();
    completedList_->hide();
}

void TournamentPanel::setSnapshot(const tempo::tournament::TournamentSnapshot& snapshot) {
    const bool active = snapshot.scheduledGames > 0;
    emptyLabel_->setVisible(!active);
    summaryLabel_->setVisible(active);
    sprtLabel_->setVisible(active);
    standingsTable_->setVisible(active);
    crosstableTable_->setVisible(active);
    runningList_->setVisible(active);
    completedList_->setVisible(active);
    if (!active) {
        return;
    }

    summaryLabel_->setText(QString("Completed %1 / %2")
        .arg(snapshot.completedGamesCount)
        .arg(snapshot.scheduledGames));

    if (snapshot.config.participants.size() == 2U) {
        sprtLabel_->setText(QString(
            "Score %.1f%% | Elo %.1f +/- %.1f | LOS %.1f%% | SPRT %.2f")
            .arg(snapshot.matchStatistics.scorePercent)
            .arg(snapshot.matchStatistics.eloDifference)
            .arg(snapshot.matchStatistics.eloError95)
            .arg(snapshot.matchStatistics.los * 100.0)
            .arg(snapshot.sprt.llr));
    } else {
        sprtLabel_->setText(QString::fromStdString(snapshot.statusMessage));
    }

    standingsTable_->clearContents();
    standingsTable_->setRowCount(static_cast<int>(snapshot.standings.size()));
    for (int row = 0; row < static_cast<int>(snapshot.standings.size()); ++row) {
        const auto& entry = snapshot.standings[static_cast<std::size_t>(row)];
        standingsTable_->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(entry.name)));
        standingsTable_->setItem(row, 1, new QTableWidgetItem(QString::number(entry.points, 'f', 1)));
        standingsTable_->setItem(row, 2, new QTableWidgetItem(QString::number(entry.games)));
        standingsTable_->setItem(row, 3, new QTableWidgetItem(QString::number(entry.wins)));
        standingsTable_->setItem(row, 4, new QTableWidgetItem(QString::number(entry.draws)));
        standingsTable_->setItem(row, 5, new QTableWidgetItem(QString::number(entry.losses)));
    }

    const int size = static_cast<int>(snapshot.config.participants.size());
    crosstableTable_->clear();
    crosstableTable_->setRowCount(size);
    crosstableTable_->setColumnCount(size);
    QStringList labels;
    for (const auto& participant : snapshot.config.participants) {
        labels.push_back(QString::fromStdString(participant.name));
    }
    crosstableTable_->setHorizontalHeaderLabels(labels);
    crosstableTable_->setVerticalHeaderLabels(labels);
    for (int row = 0; row < size; ++row) {
        for (int column = 0; column < size; ++column) {
            if (row == column) {
                crosstableTable_->setItem(row, column, new QTableWidgetItem("-"));
                continue;
            }
            const auto& record = snapshot.crosstable[static_cast<std::size_t>(row)][static_cast<std::size_t>(column)];
            crosstableTable_->setItem(
                row,
                column,
                new QTableWidgetItem(QString("%1-%2-%3").arg(record.wins).arg(record.draws).arg(record.losses)));
        }
    }

    runningList_->clear();
    for (const auto& game : snapshot.runningGames) {
        runningList_->addItem(QString("R%1: %2 vs %3")
            .arg(game.spec.round)
            .arg(QString::fromStdString(game.whiteName))
            .arg(QString::fromStdString(game.blackName)));
    }

    completedList_->clear();
    for (const auto& game : snapshot.completedGames) {
        completedList_->addItem(QString("R%1: %2 vs %3 (%4)")
            .arg(game.spec.round)
            .arg(QString::fromStdString(snapshot.config.participants[static_cast<std::size_t>(game.whiteParticipantIndex)].name))
            .arg(QString::fromStdString(snapshot.config.participants[static_cast<std::size_t>(game.blackParticipantIndex)].name))
            .arg(QString::fromStdString(game.result.reason)));
    }
}

}  // namespace tempo::gui
