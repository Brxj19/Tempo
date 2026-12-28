#pragma once

#include <optional>
#include <vector>

#include <QAbstractTableModel>
#include <QDialog>
#include <QTimer>

#include "db/game_database.hpp"

class QComboBox;
class QLabel;
class QLineEdit;
class QMenu;
class QProgressBar;
class QPushButton;
class QTableView;
class QThread;

namespace tempo::gui {

class ImportWorker;

/// The games that match a filter. More of them are read while the user scrolls.
class GameListModel : public QAbstractTableModel {
    Q_OBJECT

public:
    enum Column { White, Black, Result, Date, Opening, Moves, Event, ColumnCount };

    explicit GameListModel(tempo::db::GameDatabase& database, QObject* parent = nullptr);

    void setFilter(const tempo::db::GameFilter& filter);
    [[nodiscard]] const tempo::db::GameFilter& filter() const;
    void reload();
    [[nodiscard]] int total() const;
    [[nodiscard]] const tempo::db::GameInfo& game(int row) const;

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] int columnCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QVariant headerData(int section, Qt::Orientation orientation, int role) const override;
    [[nodiscard]] bool canFetchMore(const QModelIndex& parent) const override;
    void fetchMore(const QModelIndex& parent) override;

private:
    tempo::db::GameDatabase& database_;
    tempo::db::GameFilter filter_;
    std::vector<tempo::db::GameInfo> games_;
    int total_ = 0;
};

/// All games of the user: search, open, delete, import from PGN files and export to one. The window stays open beside the games.
class DatabaseDialog : public QDialog {
    Q_OBJECT

public:
    explicit DatabaseDialog(tempo::db::GameDatabase& database, QWidget* parent = nullptr);
    ~DatabaseDialog() override;

    /// Only games that went through this position, or all of them.
    void setPosition(const std::optional<tempo::core::Board>& position);
    /// Something was saved or deleted elsewhere.
    void refresh();
    /// Asks for files when there are none. Folders stand for all PGN files in them.
    void import(QStringList filesAndFolders = {});
    void importFolder();
    /// Writes the selected games, or all games that match the search, to one PGN file.
    void exportGames(const QString& path, bool onlySelected);
    [[nodiscard]] bool isImporting() const;

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

signals:
    void gameChosen(qint64 id);
    void gamesDeleted(const std::vector<qint64>& ids);
    void gamesImported();

private:
    void applyFilter();
    void updateState();
    void openSelected();
    void deleteSelected();
    void askForExport(bool onlySelected);
    void showProgress(int added, double done);
    void showReport(const QString& report, const QStringList& problems);
    void showProblems();
    [[nodiscard]] std::vector<qint64> selectedGames() const;

    tempo::db::GameDatabase& database_;
    GameListModel* model_ = nullptr;
    QLineEdit* playerEdit_ = nullptr;
    QComboBox* sideBox_ = nullptr;
    QLineEdit* openingEdit_ = nullptr;
    QComboBox* resultBox_ = nullptr;
    QPushButton* positionButton_ = nullptr;
    QTableView* table_ = nullptr;
    QLabel* emptyLabel_ = nullptr;
    QLabel* countLabel_ = nullptr;
    /// Tells what went wrong with the files of the last import.
    QPushButton* problemsButton_ = nullptr;
    QStringList problems_;
    QProgressBar* progress_ = nullptr;
    QPushButton* importButton_ = nullptr;
    QMenu* importMenu_ = nullptr;
    QPushButton* exportButton_ = nullptr;
    QAction* exportSelectedAction_ = nullptr;
    QAction* exportAllAction_ = nullptr;
    QPushButton* deleteButton_ = nullptr;
    QPushButton* openButton_ = nullptr;
    QTimer filterTimer_;
    std::optional<tempo::core::Board> position_;
    QThread* importThread_ = nullptr;
    ImportWorker* importWorker_ = nullptr;
};

/// "28 Dec 2026", and what is known of dates such as "2026.??.??".
[[nodiscard]] QString dateText(const QString& pgnDate);
/// "1-0" with the signs of a printed book.
[[nodiscard]] QString resultText(const QString& result);

}  // namespace tempo::gui
