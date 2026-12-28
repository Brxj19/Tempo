#include "gui/mainwindow.hpp"

#include <algorithm>

#include <QThread>

#include "core/notation.hpp"
#include "gui/panels/analysis_panel.hpp"
#include "gui/panels/notes_panel.hpp"
#include "gui/panels/openings_panel.hpp"
#include "gui/review_worker.hpp"
#include "pgn/opening_names.hpp"

namespace tempo::gui {
namespace {

constexpr int kNewestGames = 4;
/// Every move of the list gets it. With much less, the scores of similar moves differ by chance.
constexpr int kScoreTimeMs = 400;
/// Whoever steps through a game quickly doesn't start an engine at each move.
constexpr int kScoreDelayMs = 300;

/// "Giuoco Piano" for "Italian Game: Giuoco Piano" when the shown opening is an Italian Game already.
QString nameAfter(const tempo::core::Board& board, const QString& family) {
    const auto opening = tempo::pgn::openingNameAt(board);
    if (!opening.has_value()) {
        return {};
    }
    const QString name = QString::fromUtf8(opening->name.data(), static_cast<qsizetype>(opening->name.size()));
    const QString prefix = family + QStringLiteral(": ");
    return !family.isEmpty() && name.startsWith(prefix) ? name.mid(prefix.size()) : name;
}

}  // namespace

void MainWindow::createOpeningScores() {
    openingThread_ = new QThread(this);
    openingWorker_ = new ReviewWorker;
    openingWorker_->moveToThread(openingThread_);
    connect(openingThread_, &QThread::finished, openingWorker_, &QObject::deleteLater);
    connect(openingWorker_, &ReviewWorker::variationReviewed, this,
        [this](quint64 id, int row, const ReviewedPosition& position) {
            if (id == openingSearchId_ && row < static_cast<int>(openingKeys_.size())) {
                openingScores_.insert(openingKeys_[static_cast<std::size_t>(row)], position.scoreForWhite);
                analysisPanel_->openings()->moves()->setScore(row, position.scoreForWhite);
            }
        }, Qt::QueuedConnection);
    openingThread_->start();
    openingTimer_.setSingleShot(true);
    openingTimer_.setInterval(kScoreDelayMs);
    connect(&openingTimer_, &QTimer::timeout, this, &MainWindow::scoreOpenings);
}

void MainWindow::refreshOpenings() {
    // Nobody waits for a list that is not shown. Engines have the computer for themselves in a game.
    const bool shown = analysisPanel_->currentTab() == AnalysisPanel::Tab::Openings && !gameIsRunning() && !tournamentShown();
    if (!shown) {
        if (!openingState_.isEmpty()) {
            openingState_.clear();
            openingTimer_.stop();
            openingSearchId_ = openingWorker_->beginNext();
        }
        return;
    }
    OpeningsPanel* panel = analysisPanel_->openings();
    const tempo::core::Board board = displayedBoard();
    const auto& children = tab_->tree.node(tab_->node).children;
    const std::optional<tempo::core::Move> gameMove = children.empty()
        ? std::nullopt : std::optional(tab_->tree.node(children.front()).move);
    const bool enginePossible = !engines_.empty() && runningGames() == 0 && !tournamentRuns() && !tab_->reviewRunning;
    const QString engine = enginePossible ? QString::fromStdString(reviewEngine().name) : QString();
    const QString state = QStringList{QString::number(tab_->id), QString::number(tab_->node), QString::fromStdString(board.toFen()),
        gameMove.has_value() ? QString::fromStdString(tempo::core::moveToSan(*gameMove, board)) : QString(),
        QString::number(static_cast<int>(panel->source())), QString::number(database_->version()), engine}.join('|');
    if (state == openingState_) {
        return;
    }
    openingState_ = state;
    openingSearchId_ = openingWorker_->beginNext();
    if (engine != openingEngine_ && !engine.isEmpty()) {
        openingEngine_ = engine;
        openingScores_.clear();
    }

    const std::vector<tempo::db::MoveStatistics> played = database_->movesAt(board);
    int games = 0;
    for (const tempo::db::MoveStatistics& move : played) {
        games += move.games();
    }
    const auto opening = tab_->tree.opening(tab_->node);
    const QString family = opening.has_value()
        ? QString::fromUtf8(opening->name.data(), static_cast<qsizetype>(opening->name.size())).section(QStringLiteral(": "), 0, 0)
        : QString();
    std::vector<OpeningMove> moves;
    openingKeys_.clear();
    const auto add = [&](const tempo::db::MoveStatistics& statistics) {
        tempo::core::Board after = board;
        after.makeMove(statistics.move);
        const QString name = nameAfter(after, family);
        if (panel->source() == OpeningsPanel::Source::NamedOpenings && name.isEmpty()) {
            return;
        }
        const std::uint64_t key = tempo::pgn::positionKey(after);
        openingKeys_.push_back(key);
        const auto score = openingScores_.constFind(key);
        moves.push_back({statistics.move, QString::fromStdString(tempo::core::moveToSan(statistics.move, board)), name, statistics,
            score == openingScores_.constEnd() ? std::nullopt : std::optional(*score)});
    };
    for (const tempo::db::MoveStatistics& statistics : played) {
        add(statistics);
    }
    if (panel->source() == OpeningsPanel::Source::NamedOpenings) {
        // The moves that the user knows from games come first.
        for (const tempo::core::Move& move : board.legalMoves()) {
            if (std::none_of(played.begin(), played.end(), [&](const auto& known) { return known.move == move; })) {
                tempo::db::MoveStatistics never;
                never.move = move;
                add(never);
            }
        }
    }
    const QString message = panel->source() == OpeningsPanel::Source::NamedOpenings
        ? QStringLiteral("No move from here leads to an opening with a name.")
        : database_->count() == 0
        ? QStringLiteral("Your database has no games yet. Games that you play are saved in it, and you can add games from PGN files.")
        : QStringLiteral("No game in your database went on from here.");
    panel->setPosition(tab_->node == tempo::pgn::GameTree::kStart ? QString() : moveName(tab_->tree, tab_->node), games);
    panel->setMoves(std::move(moves), gameMove, message);
    tempo::db::GameFilter here;
    here.position = board;
    panel->setNewestGames(database_->find(here, kNewestGames));
    openingTimer_.start();
}

void MainWindow::scoreOpenings() {
    if (openingState_.isEmpty() || engines_.empty() || runningGames() > 0 || tournamentRuns() || tab_->reviewRunning) {
        return;
    }
    ReviewRequest request;
    request.engine = reviewEngine();
    request.startHistory = tab_->request.startPosition.history;
    request.moveTimeMs = kScoreTimeMs;
    const tempo::core::Board board = displayedBoard();
    const std::vector<tempo::core::Move> before = tab_->tree.movesTo(tab_->node);
    const std::vector<OpeningMove>& moves = analysisPanel_->openings()->moves()->moves();
    for (std::size_t row = 0; row < moves.size(); ++row) {
        if (moves[row].scoreForWhite.has_value()) {
            continue;
        }
        VariationToReview after;
        after.node = static_cast<int>(row);
        after.board = board;
        after.board.makeMove(moves[row].move);
        after.moves = before;
        after.moves.push_back(moves[row].move);
        request.variations.push_back(std::move(after));
    }
    if (request.variations.empty()) {
        return;
    }
    openingSearchId_ = openingWorker_->beginNext();
    request.id = openingSearchId_;
    QMetaObject::invokeMethod(openingWorker_, "review", Qt::QueuedConnection, Q_ARG(tempo::gui::ReviewRequest, request));
}

}  // namespace tempo::gui
