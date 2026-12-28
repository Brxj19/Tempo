#include "gui/mainwindow.hpp"

#include <algorithm>

#include <QApplication>
#include <QClipboard>
#include <QFile>
#include <QFileDialog>
#include <QInputDialog>
#include <QSaveFile>
#include <QSettings>

#include "gui/panels/engine_output_panel.hpp"
#include "pgn/pgn.hpp"

namespace tempo::gui {
namespace {

std::string tagValue(const tempo::pgn::ImportedGame& game, const std::string& name) {
    const auto tag = std::find_if(game.tags.begin(), game.tags.end(), [&](const tempo::pgn::TagPair& pair) {
        return pair.name == name;
    });
    return tag == game.tags.end() || tag->value == "?" ? std::string() : tag->value;
}

QString gameTitle(const tempo::pgn::ImportedGame& game, std::size_t number) {
    const auto text = [&](const char* tag, const char* fallback) {
        const std::string value = tagValue(game, tag);
        return QString::fromStdString(value.empty() ? std::string(fallback) : value);
    };
    return QStringLiteral("%1.  %2 - %3   %4   %5")
        .arg(number)
        .arg(text("White", "White"), text("Black", "Black"), QString::fromStdString(game.resultToken), text("Date", ""));
}

}  // namespace

tempo::match::GameResult resultFromToken(const std::string& token) {
    using tempo::match::GameOutcome;
    using tempo::match::GameTermination;
    if (token == "1-0") {
        return {GameOutcome::WhiteWin, GameTermination::Resignation, "White won"};
    }
    if (token == "0-1") {
        return {GameOutcome::BlackWin, GameTermination::Resignation, "Black won"};
    }
    if (token == "1/2-1/2") {
        return {GameOutcome::Draw, GameTermination::AdjudicationDraw, "Draw"};
    }
    return {};
}

void MainWindow::openPgn() {
    const QString path = QFileDialog::getOpenFileName(this, "Open PGN", {}, "PGN Files (*.pgn);;All Files (*)");
    if (path.isEmpty()) {
        return;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        showError("The file can't be opened: " + file.errorString());
        return;
    }

    const tempo::pgn::PgnFile pgn = tempo::pgn::readFile(file.readAll().toStdString());
    if (pgn.games.empty()) {
        showError("The PGN file can't be read. " + QString::fromStdString(pgn.problems.front().message));
        return;
    }
    std::size_t chosen = 0;
    if (pgn.games.size() > 1U) {
        QStringList titles;
        for (const tempo::pgn::ImportedGame& game : pgn.games) {
            titles.push_back(gameTitle(game, static_cast<std::size_t>(titles.size()) + 1U));
        }
        bool accepted = false;
        const QString title = QInputDialog::getItem(this, "Open PGN", "Game", titles, 0, false, &accepted);
        if (!accepted) {
            return;
        }
        chosen = static_cast<std::size_t>(std::max<qsizetype>(0, titles.indexOf(title)));
    }
    showImportedGame(pgn.games[chosen]);
    if (!pgn.problems.empty()) {
        updateStatus(QString("Game opened. %1 of %2 games in this file can't be read. Game %3: %4")
                         .arg(pgn.problems.size())
                         .arg(pgn.gameCount)
                         .arg(pgn.problems.front().gameIndex + 1U)
                         .arg(QString::fromStdString(pgn.problems.front().message)));
    }
}

void MainWindow::showImportedGame(const tempo::pgn::ImportedGame& game) {
    openTabForNewGame();
    enterIdleBoardDemo(game.initialBoard);
    const std::string white = tagValue(game, "White");
    const std::string black = tagValue(game, "Black");
    tab_->request.white.name = white.empty() ? "White" : white;
    tab_->request.black.name = black.empty() ? "Black" : black;

    tempo::match::GameSnapshot& snapshot = tab_->state.snapshot;
    for (const tempo::pgn::ImportedMoveNode& node : game.mainline.moves) {
        tempo::match::MoveRecord record;
        record.side = snapshot.board.sideToMove();
        record.move = node.move;
        record.san = node.san;
        snapshot.board.makeMove(node.move);
        snapshot.moves.push_back(record);
    }
    snapshot.result = resultFromToken(game.resultToken);
    tab_->state.legalMoves = snapshot.board.legalMoves();
    tab_->state.interactive = snapshot.board.result() == tempo::core::GameResult::Ongoing;
    tab_->knownMoveCount = static_cast<int>(snapshot.moves.size());
    tab_->importedGame = game;
    tab_->syncTree();
    tab_->tree.addVariations(game.mainline);
    for (const int node : tab_->tree.triedNodes()) {
        const tempo::pgn::GameTree::Node& tried = tab_->tree.node(node);
        if (std::vector<tempo::pgn::Drawing> drawn = tempo::pgn::drawingsOf(tried.comments); !drawn.empty()) {
            tab_->drawings[{tried.ply, tried.board.zobrist()}] = std::move(drawn);
        }
    }
    tempo::core::Board board = game.initialBoard;
    const std::vector<std::vector<tempo::pgn::Drawing>> drawings = tempo::pgn::drawingsOf(game);
    for (std::size_t ply = 0; ply < drawings.size(); ++ply) {
        if (ply > 0) {
            board.makeMove(game.mainline.moves[ply - 1].move);
        }
        if (!drawings[ply].empty()) {
            tab_->drawings[{static_cast<int>(ply), board.zobrist()}] = drawings[ply];
        }
    }
    refreshView();
    updateStatus("Game opened. Use the arrow keys to go through the moves.");
}

void MainWindow::exportPgn() {
    const std::vector<tempo::match::MoveRecord>& moves = tab_->state.snapshot.moves;
    if (moves.empty()) {
        showError("There are no moves to save");
        return;
    }
    // Taken before the question for the file, because the game goes on meanwhile.
    const std::string text = tempo::pgn::write(gameOf(*tab_));

    QString path = QFileDialog::getSaveFileName(this, "Export PGN", {}, "PGN Files (*.pgn)");
    if (path.isEmpty()) {
        return;
    }
    if (!path.contains('.')) {
        path += ".pgn";
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text) ||
        file.write(QByteArray::fromStdString(text)) < 0 || !file.commit()) {
        showError("The file can't be saved: " + file.errorString());
        return;
    }
    updateStatus("PGN saved");
}

tempo::pgn::ImportedGame MainWindow::gameOf(const GameTab& tab) const {
    const std::vector<tempo::match::MoveRecord>& moves = tab.state.snapshot.moves;
    tempo::pgn::WriteOptions options;
    options.includeAnnotations = true;
    options.includeTimeAnnotations = false;
    options.includeClocks = true;
    options.event = kDefaultEvent;
    options.site = kDefaultSite;
    options.dateOverride = tab.date;
    const auto withEditedTags = [&](tempo::pgn::ImportedGame game) {
        for (const tempo::pgn::TagPair& edited : tab.editedTags) {
            const auto known = std::find_if(game.tags.begin(), game.tags.end(),
                [&](const tempo::pgn::TagPair& tag) { return tag.name == edited.name; });
            if (known == game.tags.end()) {
                game.tags.push_back(edited);
            } else {
                known->value = edited.value;
            }
            if (edited.name == "Result") {
                game.resultToken = edited.value;
            }
        }
        return game;
    };
    std::vector<std::vector<tempo::pgn::Drawing>> drawings;
    for (int ply = 0; ply <= static_cast<int>(moves.size()); ++ply) {
        drawings.push_back(drawingsAt(tab, tab.tree.gameNode(ply)));
    }
    tempo::pgn::GameTree tree = tab.tree;
    for (const int node : tree.triedNodes()) {
        std::vector<std::string> comments = tree.node(node).comments;
        tempo::pgn::setDrawings(comments, drawingsAt(tab, node));
        tree.setComments(node, std::move(comments));
    }
    if (tab.importedGame.has_value()) {
        const auto& original = tab.importedGame->mainline.moves;
        const bool unchanged = std::equal(
            moves.begin(), moves.end(), original.begin(), original.end(),
            [](const tempo::match::MoveRecord& record, const tempo::pgn::ImportedMoveNode& node) {
                return record.move == node.move;
            });
        if (unchanged) {
            tempo::pgn::ImportedGame game = *tab.importedGame;
            // The tree has all comments of the file, with what the user changed since.
            game.mainline.leadingComments.clear();
            for (tempo::pgn::ImportedMoveNode& move : game.mainline.moves) {
                move.comments.clear();
            }
            tree.writeNotes(game.mainline);
            tempo::pgn::setDrawings(game, drawings);
            tree.writeVariations(game.mainline);
            return withEditedTags(std::move(game));
        }
        const auto keep = [&](const char* tag, std::string& option) {
            const std::string value = tagValue(*tab.importedGame, tag);
            option = value.empty() ? "?" : value;
        };
        keep("Event", options.event);
        keep("Site", options.site);
        keep("Round", options.round);
        keep("Date", *options.dateOverride);
    }
    tempo::pgn::ImportedGame game = tempo::pgn::toImportedGame(
        tempo::pgn::GameRecord{
            tab.request.white,
            tab.request.black,
            tab.request.timeControl,
            tab.request.startPosition,
            tab.state.snapshot.result,
            moves,
            drawings},
        options);
    tree.writeNotes(game.mainline);
    tempo::pgn::setDrawings(game, drawings);
    tree.writeVariations(game.mainline);
    return withEditedTags(std::move(game));
}

void MainWindow::copyEpd() {
    QApplication::clipboard()->setText(QString::fromStdString(tempo::pgn::writeEpd(displayedBoard())));
    updateStatus("Current EPD copied to clipboard");
}

}  // namespace tempo::gui
