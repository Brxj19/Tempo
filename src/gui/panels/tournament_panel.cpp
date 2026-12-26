#include "gui/panels/tournament_panel.hpp"

#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

namespace tempo::gui {
namespace {

QString resultText(tempo::match::GameOutcome outcome) {
    switch (outcome) {
        case tempo::match::GameOutcome::WhiteWin:
            return QStringLiteral("1-0");
        case tempo::match::GameOutcome::BlackWin:
            return QStringLiteral("0-1");
        case tempo::match::GameOutcome::Draw:
            return QStringLiteral("\u00bd-\u00bd");
        case tempo::match::GameOutcome::Ongoing:
            break;
    }
    return QStringLiteral("*");
}

}  // namespace

QString matchSummary(const tempo::tournament::TournamentSnapshot& snapshot) {
    const tempo::tournament::MatchStatistics& statistics = snapshot.matchStatistics;
    if (statistics.totalGames == 0) {
        return QStringLiteral("No result yet");
    }
    QString text = QStringLiteral("Score %1%  \u00b7  Elo %2 \u00b1 %3  \u00b7  better with %4%")
        .arg(statistics.scorePercent, 0, 'f', 1)
        .arg(statistics.eloDifference, 0, 'f', 0)
        .arg(statistics.eloError95, 0, 'f', 0)
        .arg(statistics.los * 100.0, 0, 'f', 1);
    if (snapshot.sprt.enabled) {
        text += QStringLiteral("  \u00b7  SPRT %1 (%2 to %3)")
            .arg(snapshot.sprt.llr, 0, 'f', 2)
            .arg(snapshot.sprt.lowerBound, 0, 'f', 2)
            .arg(snapshot.sprt.upperBound, 0, 'f', 2);
    }
    return text;
}

TournamentPanel::TournamentPanel(QWidget* parent)
    : QWidget(parent) {
    auto* outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(10, 8, 10, 10);

    emptyLabel_ = new QLabel("No tournament yet. Start one with Tournament in the toolbar.", this);
    emptyLabel_->setProperty("tempoRole", "secondary");
    emptyLabel_->setWordWrap(true);
    summaryLabel_ = new QLabel(this);
    summaryLabel_->setProperty("tempoRole", "heading");
    sprtLabel_ = new QLabel(this);
    sprtLabel_->setProperty("tempoRole", "secondary");
    standingsTable_ = new QTableWidget(this);
    standingsTable_->setColumnCount(6);
    standingsTable_->setHorizontalHeaderLabels({"Engine", "Pts", "Games", "W", "D", "L"});
    standingsTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    standingsTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    standingsTable_->setFocusPolicy(Qt::TabFocus);

    crosstableTable_ = new QTableWidget(this);
    crosstableTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    crosstableTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    crosstableTable_->setFocusPolicy(Qt::TabFocus);

    for (QTableWidget* table : {standingsTable_, crosstableTable_}) {
        table->setSelectionMode(QAbstractItemView::NoSelection);
        table->verticalHeader()->setDefaultSectionSize(28);
        table->setCornerButtonEnabled(false);
    }
    standingsTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    standingsTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    standingsTable_->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);
    standingsTable_->horizontalHeaderItem(0)->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    sprtLabel_->setWordWrap(true);

    runningList_ = new QListWidget(this);
    completedList_ = new QListWidget(this);

    content_ = new QWidget(this);
    auto* layout = new QGridLayout(content_);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setHorizontalSpacing(12);
    layout->setVerticalSpacing(6);
    const auto addSection = [&](const QString& text, QWidget* section, int row, int column, int columns) {
        auto* heading = new QLabel(text, content_);
        heading->setProperty("tempoRole", "secondary");
        heading->setContentsMargins(0, 6, 0, 0);
        layout->addWidget(heading, row, column, 1, columns);
        layout->addWidget(section, row + 1, column, 1, columns);
    };
    layout->addWidget(summaryLabel_, 0, 0, 1, 2);
    layout->addWidget(sprtLabel_, 1, 0, 1, 2);
    addSection("Standings", standingsTable_, 2, 0, 2);
    addSection("Results against each other", crosstableTable_, 4, 0, 1);
    addSection("Running", runningList_, 4, 1, 1);
    addSection("Finished", completedList_, 6, 0, 2);
    for (const int row : {3, 5, 7}) {
        layout->setRowStretch(row, 1);
    }
    for (QAbstractItemView* view : std::initializer_list<QAbstractItemView*>{
             standingsTable_, crosstableTable_, runningList_, completedList_}) {
        view->setMinimumHeight(64);
    }

    connect(completedList_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row >= 0) {
            emit completedGameSelected(row);
        }
    });

    connect(runningList_, &QListWidget::currentItemChanged, this, [this](const QListWidgetItem* item) {
        if (item != nullptr) {
            emit runningGameSelected(item->data(Qt::UserRole).toInt());
        }
    });

    outerLayout->addWidget(emptyLabel_);
    outerLayout->addWidget(content_, 1);
    outerLayout->addStretch(0);
    content_->hide();
}

void TournamentPanel::setSnapshot(const tempo::tournament::TournamentSnapshot& snapshot) {
    const bool active = snapshot.scheduledGames > 0;
    emptyLabel_->setVisible(!active);
    content_->setVisible(active);
    if (!active) {
        return;
    }

    summaryLabel_->setText(QStringLiteral("%1 of %2 games finished")
        .arg(snapshot.completedGamesCount)
        .arg(snapshot.scheduledGames));

    if (snapshot.config.participants.size() == 2U) {
        sprtLabel_->setText(matchSummary(snapshot));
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
        for (int column = 1; column < standingsTable_->columnCount(); ++column) {
            standingsTable_->item(row, column)->setTextAlignment(Qt::AlignCenter);
        }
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
    const auto cell = [](const QString& text) {
        auto* item = new QTableWidgetItem(text);
        item->setTextAlignment(Qt::AlignCenter);
        return item;
    };
    for (int row = 0; row < size; ++row) {
        for (int column = 0; column < size; ++column) {
            if (row == column) {
                crosstableTable_->setItem(row, column, cell("-"));
                continue;
            }
            const auto& record = snapshot.crosstable[static_cast<std::size_t>(row)][static_cast<std::size_t>(column)];
            crosstableTable_->setItem(
                row,
                column,
                cell(QString("%1-%2-%3").arg(record.wins).arg(record.draws).arg(record.losses)));
        }
    }

    const QSignalBlocker runningBlocker(runningList_);
    const QListWidgetItem* followed = runningList_->currentItem();
    const int followedId = followed != nullptr ? followed->data(Qt::UserRole).toInt() : -1;
    runningList_->clear();
    for (const auto& game : snapshot.runningGames) {
        auto* item = new QListWidgetItem(QStringLiteral("Round %1:  %2 - %3")
            .arg(game.spec.round)
            .arg(QString::fromStdString(game.whiteName))
            .arg(QString::fromStdString(game.blackName)), runningList_);
        item->setData(Qt::UserRole, game.spec.id);
        if (game.spec.id == followedId) {
            runningList_->setCurrentItem(item);
        }
    }

    // New results must not move the selection or open another game.
    const QSignalBlocker blocker(completedList_);
    const int selected = completedList_->currentRow();
    completedList_->clear();
    for (const auto& game : snapshot.completedGames) {
        completedList_->addItem(QStringLiteral("Round %1:  %2 - %3   %4   %5")
            .arg(game.spec.round)
            .arg(QString::fromStdString(snapshot.config.participants[static_cast<std::size_t>(game.whiteParticipantIndex)].name))
            .arg(QString::fromStdString(snapshot.config.participants[static_cast<std::size_t>(game.blackParticipantIndex)].name))
            .arg(resultText(game.result.outcome))
            .arg(QString::fromStdString(game.result.reason)));
    }
    completedList_->setCurrentRow(selected);
}

void TournamentPanel::showSelection(int runningGameId, int completedIndex) {
    const QSignalBlocker runningBlocker(runningList_);
    const QSignalBlocker completedBlocker(completedList_);
    runningList_->setCurrentRow(-1);
    for (int row = 0; row < runningList_->count(); ++row) {
        if (runningList_->item(row)->data(Qt::UserRole).toInt() == runningGameId) {
            runningList_->setCurrentRow(row);
        }
    }
    completedList_->setCurrentRow(completedIndex);
}

}  // namespace tempo::gui
