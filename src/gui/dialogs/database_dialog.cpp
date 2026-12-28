#include "gui/dialogs/database_dialog.hpp"

#include <algorithm>

#include <QComboBox>
#include <QDate>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QShortcut>
#include <QTableView>
#include <QThread>
#include <QVBoxLayout>

#include "gui/dialogs/dialog_chrome.hpp"
#include "gui/import_worker.hpp"

namespace tempo::gui {
namespace {

constexpr int kPageSize = 200;
/// A search starts when the user stops typing.
constexpr int kTypingPauseMs = 200;
/// More would make the message higher than a small screen.
constexpr int kShownProblems = 8;
constexpr int kProgressSteps = 1000;

}  // namespace

QString dateText(const QString& pgnDate) {
    const QDate date = QDate::fromString(pgnDate, QStringLiteral("yyyy.MM.dd"));
    if (date.isValid()) {
        return QLocale::c().toString(date, QStringLiteral("d MMM yyyy"));
    }
    const QString year = pgnDate.left(4);
    return year.contains('?') ? QString() : year;
}

QString resultText(const QString& result) {
    if (result == QLatin1String("1/2-1/2")) {
        return QStringLiteral("\u00bd\u2013\u00bd");
    }
    return QString(result).replace('-', QChar(0x2013));
}

GameListModel::GameListModel(tempo::db::GameDatabase& database, QObject* parent)
    : QAbstractTableModel(parent), database_(database) {
    reload();
}

void GameListModel::setFilter(const tempo::db::GameFilter& filter) {
    filter_ = filter;
    reload();
}

const tempo::db::GameFilter& GameListModel::filter() const {
    return filter_;
}

void GameListModel::reload() {
    beginResetModel();
    // What was read by scrolling stays, so that the list doesn't jump.
    games_ = database_.find(filter_, std::max(kPageSize, static_cast<int>(games_.size())));
    total_ = database_.count(filter_);
    endResetModel();
}

int GameListModel::total() const {
    return total_;
}

const tempo::db::GameInfo& GameListModel::game(int row) const {
    return games_[static_cast<std::size_t>(row)];
}

int GameListModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(games_.size());
}

int GameListModel::columnCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant GameListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid()) {
        return {};
    }
    const tempo::db::GameInfo& info = game(index.row());
    if (role == Qt::TextAlignmentRole) {
        const bool centred = index.column() == Result || index.column() == Moves;
        return QVariant(Qt::AlignVCenter | (centred ? Qt::AlignHCenter : Qt::AlignLeft));
    }
    if (role == Qt::ToolTipRole) {
        QStringList extras;
        if (info.reviewed) {
            extras.push_back(QStringLiteral("reviewed"));
        }
        if (info.hasNotes) {
            extras.push_back(QStringLiteral("with notes"));
        }
        const QString name = QStringLiteral("%1 \u2013 %2, %3").arg(info.white, info.black, info.opening);
        return extras.isEmpty() ? name : name + QStringLiteral(" (") + extras.join(QStringLiteral(", ")) + ')';
    }
    if (role != Qt::DisplayRole) {
        return {};
    }
    switch (index.column()) {
    case White: return info.white.isEmpty() ? QStringLiteral("White") : info.white;
    case Black: return info.black.isEmpty() ? QStringLiteral("Black") : info.black;
    case Result: return resultText(info.result);
    case Date: return dateText(info.date);
    case Opening: return info.eco.isEmpty() ? info.opening : info.eco + QStringLiteral("  ") + info.opening;
    case Moves: return (info.plies + 1) / 2;
    case Event: return info.event;
    default: return {};
    }
}

QVariant GameListModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation != Qt::Horizontal || section >= ColumnCount) {
        return {};
    }
    if (role == Qt::TextAlignmentRole) {
        return QVariant(Qt::AlignVCenter | (section == Result || section == Moves ? Qt::AlignHCenter : Qt::AlignLeft));
    }
    if (role != Qt::DisplayRole) {
        return {};
    }
    static const char* const names[ColumnCount] = {"White", "Black", "Result", "Date", "Opening", "Moves", "Event"};
    return QString::fromLatin1(names[section]);
}

bool GameListModel::canFetchMore(const QModelIndex& parent) const {
    return !parent.isValid() && static_cast<int>(games_.size()) < total_;
}

void GameListModel::fetchMore(const QModelIndex& parent) {
    if (parent.isValid()) {
        return;
    }
    const int first = static_cast<int>(games_.size());
    const std::vector<tempo::db::GameInfo> more = database_.find(filter_, kPageSize, first);
    if (more.empty()) {
        total_ = first;
        return;
    }
    beginInsertRows({}, first, first + static_cast<int>(more.size()) - 1);
    games_.insert(games_.end(), more.begin(), more.end());
    endInsertRows();
}

DatabaseDialog::DatabaseDialog(tempo::db::GameDatabase& database, QWidget* parent) : QDialog(parent), database_(database) {
    setWindowTitle(QStringLiteral("Games Database"));
    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(12);
    layout->addWidget(createDialogIntro(
        QStringLiteral("Every game you play is saved here. Double-click a game to open it in a tab."), this));

    auto* filters = new QHBoxLayout;
    filters->setSpacing(8);
    playerEdit_ = new QLineEdit(this);
    playerEdit_->setPlaceholderText(QStringLiteral("Player"));
    playerEdit_->setAccessibleName(QStringLiteral("Player"));
    sideBox_ = new QComboBox(this);
    sideBox_->setAccessibleName(QStringLiteral("Side of the player"));
    sideBox_->addItems({QStringLiteral("Any colour"), QStringLiteral("As White"), QStringLiteral("As Black")});
    openingEdit_ = new QLineEdit(this);
    openingEdit_->setPlaceholderText(QStringLiteral("Opening or code, such as C50"));
    openingEdit_->setAccessibleName(QStringLiteral("Opening"));
    resultBox_ = new QComboBox(this);
    resultBox_->setAccessibleName(QStringLiteral("Result"));
    resultBox_->addItem(QStringLiteral("Any result"), QString());
    resultBox_->addItem(QStringLiteral("White won"), QStringLiteral("1-0"));
    resultBox_->addItem(QStringLiteral("Black won"), QStringLiteral("0-1"));
    resultBox_->addItem(QStringLiteral("Draw"), QStringLiteral("1/2-1/2"));
    resultBox_->addItem(QStringLiteral("No result"), QStringLiteral("*"));
    for (QLineEdit* edit : {playerEdit_, openingEdit_}) {
        edit->setClearButtonEnabled(true);
        connect(edit, &QLineEdit::textChanged, &filterTimer_, qOverload<>(&QTimer::start));
    }
    connect(sideBox_, &QComboBox::currentIndexChanged, this, &DatabaseDialog::applyFilter);
    connect(resultBox_, &QComboBox::currentIndexChanged, this, &DatabaseDialog::applyFilter);
    filterTimer_.setSingleShot(true);
    filterTimer_.setInterval(kTypingPauseMs);
    connect(&filterTimer_, &QTimer::timeout, this, &DatabaseDialog::applyFilter);
    filters->addWidget(playerEdit_, 2);
    filters->addWidget(sideBox_);
    filters->addWidget(openingEdit_, 3);
    filters->addWidget(resultBox_);
    layout->addLayout(filters);
    positionButton_ = new QPushButton(QStringLiteral("Only games through the position on the board  \u00d7"), this);
    positionButton_->setToolTip(QStringLiteral("Show all games again"));
    positionButton_->setAutoDefault(false);
    connect(positionButton_, &QPushButton::clicked, this, [this]() { setPosition(std::nullopt); });
    layout->addWidget(positionButton_, 0, Qt::AlignLeft);

    model_ = new GameListModel(database_, this);
    table_ = new QTableView(this);
    table_->setAccessibleName(QStringLiteral("Games"));
    table_->setModel(model_);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    table_->setShowGrid(false);
    table_->setWordWrap(false);
    table_->verticalHeader()->hide();
    table_->verticalHeader()->setDefaultSectionSize(fontMetrics().height() + 14);
    table_->horizontalHeader()->setHighlightSections(false);
    table_->horizontalHeader()->setStretchLastSection(false);
    const int letter = fontMetrics().averageCharWidth();
    const std::pair<int, int> widths[] = {
        {GameListModel::White, 18}, {GameListModel::Black, 18}, {GameListModel::Result, 9}, {GameListModel::Date, 14},
        {GameListModel::Moves, 8}, {GameListModel::Event, 18}};
    for (const auto& [column, letters] : widths) {
        table_->setColumnWidth(column, letters * letter + 12);
    }
    table_->horizontalHeader()->setSectionResizeMode(GameListModel::Opening, QHeaderView::Stretch);
    connect(table_, &QTableView::doubleClicked, this, &DatabaseDialog::openSelected);
    connect(table_->selectionModel(), &QItemSelectionModel::selectionChanged, this, &DatabaseDialog::updateState);
    connect(model_, &QAbstractItemModel::modelReset, this, &DatabaseDialog::updateState);
    layout->addWidget(table_, 1);
    emptyLabel_ = new QLabel(this);
    emptyLabel_->setProperty("tempoRole", "secondary");
    emptyLabel_->setAlignment(Qt::AlignCenter);
    emptyLabel_->setWordWrap(true);
    layout->addWidget(emptyLabel_, 1);

    progress_ = new QProgressBar(this);
    progress_->setRange(0, kProgressSteps);
    progress_->setTextVisible(false);
    progress_->setFixedHeight(4);
    progress_->hide();
    layout->addWidget(progress_);

    auto* buttons = new QHBoxLayout;
    importButton_ = new QPushButton(this);
    deleteButton_ = new QPushButton(QStringLiteral("Delete..."), this);
    openButton_ = new QPushButton(QStringLiteral("Open"), this);
    openButton_->setDefault(true);
    importButton_->setAutoDefault(false);
    deleteButton_->setAutoDefault(false);
    countLabel_ = new QLabel(this);
    countLabel_->setProperty("tempoRole", "secondary");
    keepInWindow(countLabel_);
    problemsButton_ = new QPushButton(QStringLiteral("What went wrong?"), this);
    problemsButton_->setAutoDefault(false);
    problemsButton_->hide();
    connect(problemsButton_, &QPushButton::clicked, this, &DatabaseDialog::showProblems);
    buttons->addWidget(importButton_);
    buttons->addWidget(countLabel_, 1);
    buttons->addWidget(problemsButton_);
    buttons->addWidget(deleteButton_);
    buttons->addWidget(openButton_);
    layout->addLayout(buttons);
    connect(importButton_, &QPushButton::clicked, this, [this]() {
        if (isImporting()) {
            importWorker_->stop();
        } else {
            import();
        }
    });
    connect(deleteButton_, &QPushButton::clicked, this, &DatabaseDialog::deleteSelected);
    connect(openButton_, &QPushButton::clicked, this, &DatabaseDialog::openSelected);
    auto* remove = new QShortcut(QKeySequence::Delete, table_, nullptr, nullptr, Qt::WidgetShortcut);
    connect(remove, &QShortcut::activated, this, &DatabaseDialog::deleteSelected);

    setPosition(std::nullopt);
    fitDialogToScreen(this, QSize(1000, 620));
}

DatabaseDialog::~DatabaseDialog() {
    if (importThread_ != nullptr) {
        importWorker_->stop();
        importThread_->quit();
        importThread_->wait();
    }
}

void DatabaseDialog::setPosition(const std::optional<tempo::core::Board>& position) {
    position_ = position;
    positionButton_->setVisible(position.has_value());
    applyFilter();
}

void DatabaseDialog::refresh() {
    model_->reload();
}

void DatabaseDialog::applyFilter() {
    filterTimer_.stop();
    tempo::db::GameFilter filter;
    filter.player = playerEdit_->text();
    if (sideBox_->currentIndex() > 0) {
        filter.side = sideBox_->currentIndex() == 1 ? tempo::core::Color::White : tempo::core::Color::Black;
    }
    filter.opening = openingEdit_->text();
    filter.result = resultBox_->currentData().toString();
    filter.position = position_;
    model_->setFilter(filter);
}

void DatabaseDialog::updateState() {
    const std::vector<qint64> selected = selectedGames();
    openButton_->setEnabled(selected.size() == 1U);
    deleteButton_->setEnabled(!selected.empty());
    if (!isImporting()) {
        importButton_->setText(QStringLiteral("Import PGN Files..."));
        const int games = model_->total();
        countLabel_->setText(games == 1 ? QStringLiteral("1 game") : QStringLiteral("%1 games").arg(QLocale::c().toString(games)));
    }
    const bool empty = model_->rowCount() == 0;
    table_->setVisible(!empty);
    emptyLabel_->setVisible(empty);
    emptyLabel_->setText(database_.count() == 0
        ? QStringLiteral("No games yet. Play one, or import a PGN file.")
        : QStringLiteral("No game matches this search."));
}

std::vector<qint64> DatabaseDialog::selectedGames() const {
    std::vector<qint64> ids;
    for (const QModelIndex& row : table_->selectionModel()->selectedRows()) {
        ids.push_back(model_->game(row.row()).id);
    }
    return ids;
}

void DatabaseDialog::openSelected() {
    const std::vector<qint64> selected = selectedGames();
    if (selected.size() == 1U) {
        emit gameChosen(selected.front());
    }
}

void DatabaseDialog::deleteSelected() {
    const std::vector<qint64> selected = selectedGames();
    if (selected.empty()) {
        return;
    }
    QMessageBox box(QMessageBox::Question, QStringLiteral("Delete Games"),
        (selected.size() == 1U ? QStringLiteral("Do you want to delete this game?")
                               : QStringLiteral("Do you want to delete these %1 games?").arg(selected.size())) +
            QStringLiteral(" It can't be undone."),
        QMessageBox::Cancel, this);
    const QPushButton* yes = box.addButton(QStringLiteral("Delete"), QMessageBox::AcceptRole);
    box.setDefaultButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton() != yes) {
        return;
    }
    const bool deleted = database_.remove(selected);
    if (deleted) {
        emit gamesDeleted(selected);
    }
    refresh();
    if (!deleted) {
        countLabel_->setText(QStringLiteral("The games can't be deleted: ") + database_.error());
    }
}

bool DatabaseDialog::isImporting() const {
    return importThread_ != nullptr;
}

void DatabaseDialog::import(QStringList files) {
    if (isImporting()) {
        return;
    }
    if (files.isEmpty()) {
        files = QFileDialog::getOpenFileNames(this, QStringLiteral("Import PGN Files"), {},
            QStringLiteral("PGN Files (*.pgn);;All Files (*)"));
    }
    if (files.isEmpty()) {
        return;
    }
    importThread_ = new QThread(this);
    importWorker_ = new ImportWorker(database_.path());
    importWorker_->moveToThread(importThread_);
    connect(importThread_, &QThread::finished, importWorker_, &QObject::deleteLater);
    connect(importWorker_, &ImportWorker::progressed, this, &DatabaseDialog::showProgress);
    connect(importWorker_, &ImportWorker::finished, this, &DatabaseDialog::showReport);
    connect(importThread_, &QThread::started, importWorker_, [worker = importWorker_, files]() { worker->import(files); });
    importButton_->setText(QStringLiteral("Stop"));
    problemsButton_->hide();
    showProgress(0, 0.0);
    progress_->show();
    importThread_->start();
}

void DatabaseDialog::showProgress(int added, double done) {
    progress_->setValue(static_cast<int>(done * kProgressSteps));
    countLabel_->setText(QStringLiteral("Importing... %1 games added").arg(QLocale::c().toString(added)));
}

void DatabaseDialog::showReport(const QString& report, const QStringList& problems) {
    importThread_->quit();
    importThread_->wait();
    importThread_->deleteLater();
    importThread_ = nullptr;
    importWorker_ = nullptr;
    progress_->hide();
    refresh();
    countLabel_->setText(report);
    problems_ = problems;
    problemsButton_->setVisible(!problems.isEmpty());
    emit gamesImported();
}

void DatabaseDialog::showProblems() {
    QMessageBox box(QMessageBox::Warning, QStringLiteral("Import PGN Files"),
        QStringLiteral("These files could not be imported completely:"), QMessageBox::Ok, this);
    QString text = problems_.mid(0, kShownProblems).join(QStringLiteral("\n\n"));
    if (problems_.size() > kShownProblems) {
        text += QStringLiteral("\n\nAnd %1 more.").arg(problems_.size() - kShownProblems);
    }
    box.setInformativeText(text);
    box.exec();
}

}  // namespace tempo::gui
