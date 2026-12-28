#include <optional>

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QDockWidget>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QImage>
#include <QFile>
#include <QLabel>
#include <QMimeData>
#include <QMouseEvent>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QProxyStyle>
#include <QPushButton>
#include <QStatusBar>
#include <QSettings>
#include <QThread>
#include <QTimer>
#include <QToolButton>
#include <QTableView>
#include <QTemporaryDir>
#include <QtTest/QTest>

#include <gtest/gtest.h>

#include "core/notation.hpp"
#include "core/variant.hpp"
#include "engine/settings_store.hpp"
#include "gui/analysis_text.hpp"
#include "gui/analysis_worker.hpp"
#include "gui/chess_text.hpp"
#include "gui/game_review.hpp"
#include "gui/game_worker.hpp"
#include "gui/board/board_stage.hpp"
#include "gui/board/board_widget.hpp"
#include "gui/board/eval_bar.hpp"
#include "gui/board/piece_motion.hpp"
#include "gui/board/player_strip.hpp"
#include "gui/clock_text.hpp"
#include "gui/dialogs/database_dialog.hpp"
#include "gui/dialogs/new_game_dialog.hpp"
#include "gui/dialogs/save_pgn_dialog.hpp"
#include "gui/engine_support.hpp"
#include "gui/icons.hpp"
#include "gui/mainwindow.hpp"
#include "gui/move_rating.hpp"
#include "gui/panels/analysis_panel.hpp"
#include "gui/panels/engine_lines.hpp"
#include "gui/panels/engine_output_panel.hpp"
#include "gui/panels/eval_graph.hpp"
#include "gui/panels/game_tab_bar.hpp"
#include "gui/panels/move_list_panel.hpp"
#include "gui/panels/move_text.hpp"
#include "gui/panels/notes_panel.hpp"
#include "gui/panels/openings_panel.hpp"
#include "gui/panels/opening_label.hpp"
#include "gui/panels/review_panel.hpp"
#include "gui/panels/tournament_panel.hpp"
#include "gui/practice.hpp"
#include "gui/rating_icon.hpp"
#include "gui/review_worker.hpp"
#include "gui/sound_player.hpp"
#include "gui/stored_review.hpp"
#include "gui/toggle_switch.hpp"
#include "pgn/game_tree.hpp"

namespace {

using tempo::core::Color;
using tempo::core::Square;
using tempo::engine::SearchScore;
using tempo::engine::SearchScoreKind;

tempo::core::Board boardFrom(const char* fen) {
    const auto board = tempo::core::Board::fromFen(fen);
    EXPECT_TRUE(board.hasValue()) << fen;
    return board.value();
}

tempo::match::ClockState clockWith(int remainingMs) {
    tempo::match::ClockState state;
    state.remainingMs = remainingMs;
    return state;
}

tempo::engine::EngineDefinition engineNamed(const char* name) {
    tempo::engine::EngineDefinition engine;
    engine.name = name;
    engine.executablePath = "/no/such/engine";
    return engine;
}

// REQ-GUI-01a: every square has the same whole number of pixels, at any window size.
TEST(GuiBoard, SquaresAreEqualAndFillTheBoardAtEverySize) {
    tempo::gui::BoardWidget widget;
    for (int size = 240; size <= 900; size += 7) {
        widget.resize(size, size + size % 5);
        const QRect board = widget.boardRect();
        ASSERT_EQ(board.width(), board.height());
        ASSERT_EQ(board.width() % 8, 0) << size;
        ASSERT_TRUE(widget.rect().contains(board)) << size;

        QRect united;
        int area = 0;
        for (int square = 0; square < 64; ++square) {
            const QRect rect = widget.squareRect(static_cast<Square>(square));
            ASSERT_EQ(rect.width(), board.width() / 8);
            ASSERT_EQ(rect.height(), board.width() / 8);
            united = united.united(rect);
            area += rect.width() * rect.height();
        }
        ASSERT_EQ(united, board);
        ASSERT_EQ(area, board.width() * board.height());
    }
}

// REQ-GUI-01b
TEST(GuiBoard, ClicksReachTheSquareUnderThePointerWhenFlipped) {
    for (const bool flipped : {false, true}) {
        tempo::gui::BoardWidget widget;
        const auto board = tempo::core::standardRules().initialBoard();
        widget.resize(503, 517);
        widget.setBoard(board);
        widget.setLegalMoves(board.legalMoves());
        widget.setInteractive(true);
        widget.setBoardFlipped(flipped);
        std::optional<tempo::core::Move> played;
        QObject::connect(
            &widget, &tempo::gui::BoardWidget::moveRequested, &widget,
            [&](const tempo::core::Move& move, bool) { played = move; });
        widget.show();

        // The outermost pixels of a square still belong to it.
        QTest::mouseClick(&widget, Qt::LeftButton, {}, widget.squareRect(Square::G1).topLeft());
        QTest::mouseClick(&widget, Qt::LeftButton, {}, widget.squareRect(Square::F3).bottomRight());
        ASSERT_TRUE(played.has_value()) << flipped;
        EXPECT_EQ(played->from, Square::G1);
        EXPECT_EQ(played->to, Square::F3);
    }
}

tempo::gui::PieceArray piecesOf(const tempo::core::Board& board) {
    tempo::gui::PieceArray pieces{};
    for (std::size_t index = 0; index < pieces.size(); ++index) {
        pieces[index] = board.pieceAt(static_cast<Square>(index));
    }
    return pieces;
}

std::vector<tempo::gui::PieceMotion> motionsFor(const char* fen, const char* uci, bool takenBack = false) {
    const auto before = boardFrom(fen);
    const auto after = before.afterMove(tempo::core::moveFromUci(uci, before).value());
    return takenBack ? tempo::gui::planMotions(piecesOf(after), piecesOf(before))
                     : tempo::gui::planMotions(piecesOf(before), piecesOf(after));
}

// REQ-GUI-01b
TEST(GuiMotion, EveryKindOfMoveHasItsMotions) {
    using Kind = tempo::gui::PieceMotion::Kind;
    using tempo::core::PieceType;
    const auto capture = motionsFor("4k3/8/8/3p4/4P3/8/8/4K3 w - - 0 1", "e4d5");
    ASSERT_EQ(capture.size(), 2U);
    EXPECT_EQ(capture[0].square, Square::D5);
    EXPECT_EQ(capture[0].from, tempo::gui::squareMiddle(Square::E4));
    EXPECT_EQ(capture[1].kind, Kind::Vanish);
    EXPECT_EQ(capture[1].piece.color, Color::Black);

    const auto enPassant = motionsFor("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1", "e5d6");
    ASSERT_EQ(enPassant.size(), 2U);
    EXPECT_EQ(enPassant[1].from, tempo::gui::squareMiddle(Square::D5));

    const auto castling = motionsFor("4k3/8/8/8/8/8/8/4K2R w K - 0 1", "e1g1");
    ASSERT_EQ(castling.size(), 2U);
    EXPECT_EQ(castling[0].kind, Kind::Glide);
    EXPECT_EQ(castling[1].kind, Kind::Glide);

    // The pawn travels, the queen is there at the end; and the other way round
    for (const bool takenBack : {false, true}) {
        const auto promotion = motionsFor("4k3/P7/8/8/8/8/8/4K3 w - - 0 1", "a7a8q", takenBack);
        ASSERT_EQ(promotion.size(), 1U);
        EXPECT_EQ(promotion[0].piece.type, PieceType::Pawn);
        EXPECT_EQ(promotion[0].square, takenBack ? Square::A7 : Square::A8);
    }
    const auto takenBack = motionsFor("4k3/8/8/3p4/4P3/8/8/4K3 w - - 0 1", "e4d5", true);
    ASSERT_EQ(takenBack.size(), 2U);
    EXPECT_EQ(takenBack[1].kind, Kind::Appear);

    // Another game is not a move
    EXPECT_TRUE(tempo::gui::planMotions(
        piecesOf(tempo::core::standardRules().initialBoard()), piecesOf(boardFrom("4k3/8/8/8/8/8/8/4K3 w - - 0 1"))).empty());
}

// REQ-GUI-01b
TEST(GuiMotion, StartsAndEndsSlowly) {
    const auto motion = motionsFor("4k3/8/8/8/8/8/8/R3K3 w - - 0 1", "a1a8").front();
    const int duration = motion.durationMs;
    const auto rankAt = [&](double share) { return motion.placeAt(static_cast<int>(duration * share)).y(); };
    EXPECT_DOUBLE_EQ(rankAt(0.0), 0.5);
    EXPECT_DOUBLE_EQ(rankAt(1.0), 7.5);
    EXPECT_NEAR(rankAt(0.5), 4.0, 0.1);
    const double start = rankAt(0.2) - rankAt(0.0);
    const double middle = rankAt(0.6) - rankAt(0.4);
    const double end = rankAt(1.0) - rankAt(0.8);
    EXPECT_GT(middle, 5.0 * start);
    EXPECT_GT(middle, 5.0 * end);
}

// REQ-GUI-01b
TEST(GuiMotion, AQuickAnswerDoesNotMakeAPieceJump) {
    tempo::gui::BoardWidget widget;
    widget.setBoardTheme("none");
    widget.resize(480, 480);
    auto board = tempo::core::standardRules().initialBoard();
    widget.setBoard(board);
    widget.show();
    QTest::qWait(20);
    const QImage still = widget.grab().toImage();
    const auto play = [&](const char* uci) {
        board.makeMove(tempo::core::moveFromUci(uci, board).value());
        widget.setBoard(board);
    };
    const auto shows = [&](Square square, const QImage& picture) {
        return widget.grab().toImage().copy(widget.squareRect(square)) == picture.copy(widget.squareRect(square));
    };
    play("e2e4");
    QTest::qWait(70);
    play("e7e5");
    // White's pawn is still on its way
    QTest::qWait(10);
    const QImage under = widget.grab().toImage();
    QTest::qWait(600);
    EXPECT_FALSE(shows(Square::E4, under));
    // At the end everything stands where a board without motion shows it
    tempo::gui::BoardWidget plain;
    plain.setAnimateMoves(false);
    plain.setBoardTheme("none");
    plain.resize(480, 480);
    plain.setBoard(board);
    plain.show();
    EXPECT_EQ(widget.grab().toImage(), plain.grab().toImage());
    EXPECT_NE(widget.grab().toImage(), still);
}

// REQ-GUI-02f
TEST(GuiMaterial, EqualTradesCancelOut) {
    const auto start = tempo::core::standardRules().initialBoard();
    EXPECT_TRUE(tempo::gui::materialBalance(start, Color::White).won.empty());

    // Both queens are gone, and Black also lost a rook.
    const auto traded = boardFrom("1nb1kbnr/pppppppp/8/8/8/8/PPPPPPPP/RNB1KBNR w KQk - 0 1");
    const auto white = tempo::gui::materialBalance(traded, Color::White);
    ASSERT_EQ(white.won.size(), 1U);
    EXPECT_EQ(white.points, 5);
    const auto black = tempo::gui::materialBalance(traded, Color::Black);
    EXPECT_TRUE(black.won.empty());
    EXPECT_LE(black.points, 0);
}

// REQ-GUI-02c
TEST(GuiClock, TextFitsTheTimeLeft) {
    EXPECT_EQ(tempo::gui::clockText({}), QString());
    EXPECT_EQ(tempo::gui::clockText(clockWith(3723000)), QStringLiteral("1:02:03"));
    EXPECT_EQ(tempo::gui::clockText(clockWith(297999)), QStringLiteral("04:57"));
    EXPECT_EQ(tempo::gui::clockText(clockWith(9450)), QStringLiteral("09.4"));
    EXPECT_EQ(tempo::gui::clockText(clockWith(-20)), QStringLiteral("00.0"));
}

// REQ-GUI-02d, REQ-GUI-02e
TEST(GuiScore, IsAlwaysFromWhitesSide) {
    const SearchScore good{SearchScoreKind::Centipawns, 150};
    EXPECT_EQ(tempo::gui::whiteScore(good, Color::White).value, 150);
    EXPECT_EQ(tempo::gui::whiteScore(good, Color::Black).value, -150);

    EXPECT_DOUBLE_EQ(tempo::gui::whiteShare({SearchScoreKind::Centipawns, 0}), 0.5);
    const double ahead = tempo::gui::whiteShare(good);
    EXPECT_GT(ahead, 0.5);
    EXPECT_NEAR(ahead + tempo::gui::whiteShare({SearchScoreKind::Centipawns, -150}), 1.0, 1e-9);
    EXPECT_GT(tempo::gui::whiteShare({SearchScoreKind::Mate, 3}), ahead);
    EXPECT_LT(tempo::gui::whiteShare({SearchScoreKind::Mate, -3}), 0.1);
}

TEST(GuiEngineOutput, BigNumbersAreShort) {
    EXPECT_EQ(tempo::gui::compactNumber(950), QStringLiteral("950"));
    EXPECT_EQ(tempo::gui::compactNumber(12345), QStringLiteral("12k"));
    EXPECT_EQ(tempo::gui::compactNumber(4500000), QStringLiteral("4.5M"));
}

// REQ-GUI-03f: names and clocks line up with the board, whatever the shape of the window.
TEST(GuiStage, StripsAreAsWideAsTheBoard) {
    tempo::gui::BoardStage stage;
    for (const QSize size : {QSize(500, 700), QSize(900, 620), QSize(1301, 877), QSize(640, 640)}) {
        stage.resize(size);
        stage.show();
        QApplication::processEvents();
        const auto* board = stage.board();
        const QRect squares = board->boardRect().translated(board->pos());
        for (const QWidget* strip : {
                 static_cast<const QWidget*>(stage.topStrip()), static_cast<const QWidget*>(stage.bottomStrip())}) {
            EXPECT_EQ(strip->x(), squares.x());
            EXPECT_EQ(strip->width(), squares.width());
            EXPECT_TRUE(stage.rect().contains(strip->geometry()));
        }
        EXPECT_LE(stage.topStrip()->geometry().bottom(), squares.top());
        EXPECT_GE(stage.bottomStrip()->geometry().top(), squares.bottom());
        EXPECT_LT(stage.evalBar()->geometry().right(), squares.left());
    }
}

// REQ-GUI-03c: the percent sign used to be printed as "%.1f".
TEST(GuiTournament, SummaryHasNoFormatCodes) {
    tempo::tournament::TournamentSnapshot snapshot;
    snapshot.config.participants = {{"Alpha", {}, {}}, {"Beta", {}, {}}};
    EXPECT_EQ(tempo::gui::matchSummary(snapshot), QStringLiteral("No result yet"));

    snapshot.matchStatistics.totalGames = 6;
    snapshot.matchStatistics.scorePercent = 66.7;
    const QString summary = tempo::gui::matchSummary(snapshot);
    EXPECT_FALSE(summary.contains(QStringLiteral("%.")));
    EXPECT_TRUE(summary.contains(QStringLiteral("66.7%")));
}

// REQ-GUI-03a: an engine plays under its own name, and a game with a person is never ended early.
TEST(GuiNewGame, EngineNameAndNoEarlyEndAgainstAPerson) {
    const tempo::gui::NewGameDialog dialog({}, {engineNamed("Alpha")});
    const auto config = dialog.buildConfig();
    ASSERT_TRUE(config.hasValue());
    EXPECT_EQ(config.value().white.kind, tempo::match::PlayerKind::Human);
    EXPECT_EQ(config.value().black.kind, tempo::match::PlayerKind::Engine);
    EXPECT_EQ(config.value().black.name, "Alpha");
    EXPECT_FALSE(config.value().adjudication.drawScoreThresholdCp.has_value());
    EXPECT_FALSE(config.value().adjudication.resignScoreThresholdCp.has_value());
}

// REQ-GUI-03f: toolbar pictures take the colour of the text, so they are visible in both themes.
TEST(GuiIcons, AreDrawnInTheGivenColour) {
    for (const QColor colour : {QColor(Qt::white), QColor(Qt::black)}) {
        const QImage image =
            tempo::gui::uiIcon(tempo::gui::UiIcon::NewGame, colour, Qt::gray).pixmap(32, 32).toImage();
        int solid = 0;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                const QColor pixel = image.pixelColor(x, y);
                if (pixel.alpha() == 255) {
                    ++solid;
                    ASSERT_EQ(pixel.rgb(), colour.rgb());
                }
            }
        }
        EXPECT_GT(solid, 0);
    }
}

// REQ-GUI-03f
TEST(GuiMainWindow, TournamentPanelWaitsForATournament) {
#ifdef Q_OS_LINUX
    tempo::gui::MainWindow window;
    window.resize(1200, 780);
    window.show();
    QApplication::processEvents();
    const auto* tournament = window.findChild<QDockWidget*>("tournament_dock");
    auto* moves = window.findChild<QDockWidget*>("move_list_dock");
    ASSERT_NE(tournament, nullptr);
    ASSERT_NE(moves, nullptr);
    EXPECT_TRUE(tournament->isHidden());
    EXPECT_TRUE(moves->isVisible());

    const auto* stage = window.findChild<tempo::gui::BoardStage*>();
    ASSERT_NE(stage, nullptr);
    // The panels stay narrow, and the board is as large as the height of the window allows, once it has settled.
    const auto boardWidth = [&] { return stage->board()->boardRect().width(); };
    EXPECT_TRUE(QTest::qWaitFor([&] { return moves->width() >= 340 && moves->width() <= 620 && boardWidth() > 500; }, 2000))
        << moves->width() << ", " << boardWidth();
    // Also after the window changed its size.
    window.resize(1600, 700);
    EXPECT_TRUE(QTest::qWaitFor([&] { return stage->width() > 950 && moves->width() == 620; }, 2000))
        << moves->width() << ", " << boardWidth();
    window.resize(960, 700);
    EXPECT_TRUE(QTest::qWaitFor([&] { return stage->width() < 700 && boardWidth() > 440 && moves->width() < 500; }, 2000)) << boardWidth();

    // A width that the user chose stays.
    QTest::qWait(20);
    window.resizeDocks({moves}, {360}, Qt::Horizontal);
    QTest::qWait(20);
    // With other fonts the content may need a little more.
    const int chosen = moves->width();
    window.resize(1400, 700);
    QTest::qWait(50);
    EXPECT_EQ(moves->width(), chosen);
#else
    GTEST_SKIP() << "The window would read the settings of the person who runs the tests.";
#endif
}

tempo::engine::EngineDefinition thinkingEngine() {
    tempo::engine::EngineDefinition engine = engineNamed("Thinker");
    engine.executablePath = std::string(TEMPO_TEST_BINARY_DIR) + "/tempo_mock_engine";
    engine.arguments = {"uci", "thinks_until_stop"};
    return engine;
}

/// Runs a worker as the window does.
template <typename Worker>
struct WorkerThread {
    WorkerThread() {
        worker->moveToThread(&thread);
        QObject::connect(&thread, &QThread::finished, worker, &QObject::deleteLater);
        thread.start();
    }
    ~WorkerThread() {
        thread.quit();
        thread.wait();
    }
    QThread thread;
    Worker* worker = new Worker;
};

// REQ-MATCH-01b: the window is never kept waiting by an engine that thinks.
TEST(GuiGameWorker, APersonResignsWhileTheEngineThinksAndTheNextGameStartsAtOnce) {
    tempo::gui::registerGuiMetaTypes();
    tempo::gui::GameStateUpdate newest;
    QObject receiver;
    WorkerThread<tempo::gui::GameWorker> game;
    QObject::connect(
        game.worker, &tempo::gui::GameWorker::stateUpdated, &receiver,
        [&](const tempo::gui::GameStateUpdate& update) { newest = update; });

    tempo::gui::GameStartRequest request;
    request.white = {tempo::match::PlayerKind::Engine, "Thinker", thinkingEngine()};
    request.black = {tempo::match::PlayerKind::Human, "Me", std::nullopt};
    request.timeControl.periods = {{0, 300000, false}};
    request.startPosition = tempo::match::StartPosition::standard();
    const auto start = [&] {
        request.id = game.worker->beginNextGame();
        QMetaObject::invokeMethod(
            game.worker, "startGame", Qt::QueuedConnection, Q_ARG(tempo::gui::GameStartRequest, request));
        return QTest::qWaitFor(
            [&] { return newest.gameId == request.id && newest.engineTurn && newest.snapshot.clockRunningFor.has_value(); },
            3000);
    };
    ASSERT_TRUE(start());
    QTest::qWait(150);
    game.worker->requestResignation(Color::Black);
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return newest.snapshot.result.outcome == tempo::match::GameOutcome::WhiteWin; }, 2000));
    EXPECT_EQ(newest.snapshot.result.termination, tempo::match::GameTermination::Resignation);

    ASSERT_TRUE(start());
    QTest::qWait(150);
    // A new game while the engine of the old one thinks.
    ASSERT_TRUE(start());
    EXPECT_EQ(newest.snapshot.result.outcome, tempo::match::GameOutcome::Ongoing);
    game.worker->beginNextGame();
}

// REQ-MATCH-01d: a search goes on until the position changes.
TEST(GuiAnalysisWorker, ANewPositionEndsTheSearchOfTheOldOne) {
    tempo::gui::registerGuiMetaTypes();
    QObject receiver;
    quint64 newest = 0;
    WorkerThread<tempo::gui::AnalysisWorker> analysis;
    QObject::connect(
        analysis.worker, &tempo::gui::AnalysisWorker::engineOutputUpdated, &receiver,
        [&](const tempo::gui::EngineOutputLine& line) { newest = line.searchId; });
    tempo::gui::AnalysisStartRequest start;
    start.engine = thinkingEngine();
    QMetaObject::invokeMethod(
        analysis.worker, "startAnalysis", Qt::QueuedConnection, Q_ARG(tempo::gui::AnalysisStartRequest, start));
    tempo::core::Board board = tempo::core::standardRules().initialBoard();
    for (int ply = 0; ply < 3; ++ply) {
        tempo::gui::AnalysisPositionRequest position;
        position.id = analysis.worker->beginNextSearch();
        position.board = board;
        QMetaObject::invokeMethod(
            analysis.worker, "setPosition", Qt::QueuedConnection, Q_ARG(tempo::gui::AnalysisPositionRequest, position));
        ASSERT_TRUE(QTest::qWaitFor([&] { return newest == position.id; }, 2000)) << ply;
        board.makeMove(board.legalMoves().front());
    }
    analysis.worker->beginNextSearch();
}

// REQ-GUI-02d: a score in words, for people who don't read engine numbers.
TEST(GuiAnalysisText, ScoresBecomeSentences) {
    const auto pawns = [](int value) { return SearchScore{SearchScoreKind::Centipawns, value}; };
    const auto mate = [](int value) { return SearchScore{SearchScoreKind::Mate, value}; };
    EXPECT_EQ(tempo::gui::verdictText(pawns(-49)), "The position is equal.");
    EXPECT_EQ(tempo::gui::verdictText(pawns(50)), "White is slightly better.");
    EXPECT_EQ(tempo::gui::verdictText(pawns(-100)), "Black is clearly better.");
    EXPECT_EQ(tempo::gui::verdictText(pawns(300)), "White is winning.");
    EXPECT_EQ(tempo::gui::verdictText(mate(1)), "White can checkmate in 1 move.");
    EXPECT_EQ(tempo::gui::verdictText(mate(-4)), "Black can force checkmate in 4 moves.");

    EXPECT_EQ(tempo::gui::shortScore(pawns(234)), "+2.3");
    EXPECT_EQ(tempo::gui::shortScore(pawns(-4)), "0.0");
    EXPECT_EQ(tempo::gui::shortScore(pawns(-61)), "-0.6");
    EXPECT_EQ(tempo::gui::shortScore(mate(-3)), "#-3");
}

TEST(GuiAnalysisText, LinesHaveMoveNumbers) {
    auto board = tempo::core::standardRules().initialBoard();
    const auto start = board;
    std::vector<tempo::core::Move> moves;
    for (const char* san : {"e4", "e5", "Nf3"}) {
        moves.push_back(tempo::core::moveFromSan(san, board).value());
        board.makeMove(moves.back());
    }
    EXPECT_EQ(tempo::gui::numberedLine(start, moves, 8), "1. e4 e5 2. Nf3");
    EXPECT_EQ(tempo::gui::numberedLine(start, moves, 1), "1. e4");
    EXPECT_EQ(
        tempo::gui::numberedLine(start.afterMove(moves[0]), {moves[1], moves[2]}, 8), "1... e5 2. Nf3");
}

TEST(GuiAnalysisText, FinishedGamesAndPasses) {
    const auto mated = boardFrom("rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3");
    EXPECT_EQ(tempo::gui::finishedText(mated), "Checkmate. Black won.");
    EXPECT_EQ(tempo::gui::finishedText(boardFrom("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1")), "Stalemate. The game is a draw.");
    EXPECT_FALSE(tempo::gui::boardAfterPass(mated).has_value());

    const auto board = boardFrom("rnbqkbnr/ppp1pppp/8/3pP3/8/8/PPPP1PPP/RNBQKBNR w KQkq d6 0 3");
    EXPECT_TRUE(tempo::gui::finishedText(board).isEmpty());
    const auto passed = tempo::gui::boardAfterPass(board);
    ASSERT_TRUE(passed.has_value());
    EXPECT_EQ(passed->sideToMove(), Color::Black);
    EXPECT_FALSE(passed->enPassantSquare().has_value());
}

// REQ-MATCH-01d, REQ-GUI-02d: the answer in words, with the lines and their scores below.
TEST(GuiEnginePanel, AnAnalysisAnswersInWordsAndShowsItsLines) {
    tempo::gui::EngineOutputPanel panel;
    panel.resize(400, 320);
    panel.show();
    const auto labelNamed = [&](const char* name) -> QLabel* {
        for (QLabel* label : panel.findChildren<QLabel*>()) {
            if (label->accessibleName() == name) {
                return label;
            }
        }
        return nullptr;
    };
    const auto* answer = labelNamed("Who is better and what to play");
    ASSERT_NE(answer, nullptr);
    QToolButton* options = nullptr;
    for (QToolButton* button : panel.findChildren<QToolButton*>()) {
        options = button->text() == "Options" ? button : options;
    }
    ASSERT_NE(options, nullptr);
    const auto* engines = panel.findChild<QComboBox*>();
    const auto* lines = panel.findChild<tempo::gui::EngineLines*>();
    auto* toggle = panel.findChild<tempo::gui::ToggleSwitch*>();

    panel.setAnalysisAvailable(true);
    EXPECT_TRUE(toggle->isVisible());
    EXPECT_FALSE(toggle->isChecked());
    EXPECT_FALSE(lines->isVisible());

    const auto board = tempo::core::standardRules().initialBoard();
    const auto line = [&](int rank, int score, const char* san) {
        tempo::engine::SearchInfo info;
        info.depth = 12;
        info.multiPv = rank;
        info.score = SearchScore{SearchScoreKind::Centipawns, score};
        info.pv = {tempo::core::moveFromSan(san, board).value()};
        return tempo::gui::makeEngineOutputLine("Thinker", true, board, info);
    };
    panel.beginAnalysis({"Thinker"}, 0, 3);
    panel.setAnalysedPosition(board, false);
    panel.updateLine(line(1, 54, "Nf3"));
    panel.updateLine(line(2, 31, "e4"));
    EXPECT_TRUE(toggle->isChecked());
    EXPECT_EQ(labelNamed("Score")->text(), "+0.5");
    EXPECT_EQ(answer->text(), "White is slightly better. Best move for White: Nf3");
    EXPECT_TRUE(lines->isVisible());
    EXPECT_EQ(lines->plainText(), "+0.5  1. Nf3\n+0.3  1. e4");
    EXPECT_FALSE(engines->isVisible());
    options->click();
    EXPECT_TRUE(engines->isVisible());

    // A threat is about another position, so the score of the real one stays.
    const auto passed = *tempo::gui::boardAfterPass(board);
    tempo::engine::SearchInfo info;
    info.score = SearchScore{SearchScoreKind::Centipawns, 300};
    info.pv = {tempo::core::moveFromSan("e5", passed).value()};
    panel.setAnalysedPosition(passed, true);
    panel.updateLine(tempo::gui::makeEngineOutputLine("Thinker", true, passed, info));
    EXPECT_EQ(labelNamed("Score")->text(), "+0.5");
    EXPECT_EQ(answer->text(), "If it were Black's turn, Black would play e5.");

    panel.endAnalysis();
    EXPECT_FALSE(toggle->isChecked());
    EXPECT_FALSE(engines->isVisible());
}

// REQ-MATCH-01d: the engine's arrow survives a click, which clears the user's own, and goes with the position.
TEST(GuiBoard, TheEngineArrowBelongsToThePosition) {
    tempo::gui::BoardWidget board;
    board.resize(480, 480);
    auto position = tempo::core::standardRules().initialBoard();
    board.setBoard(position);
    const QImage plain = board.grab().toImage();
    const auto move = tempo::core::moveFromSan("e4", position).value();
    board.showEngineMove(move);
    EXPECT_NE(board.grab().toImage(), plain);
    board.clearDrawingOverlay();
    EXPECT_EQ(board.engineMove(), move);

    position.makeMove(move);
    board.setBoard(position);
    EXPECT_FALSE(board.engineMove().has_value());
}

void rightDrag(
    tempo::gui::BoardWidget& board, Square from, QPoint to, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
    const QPoint start = board.squareRect(from).center();
    QTest::mousePress(&board, Qt::RightButton, modifiers, start);
    // QTest::mouseMove() sends no buttons.
    QMouseEvent move(
        QEvent::MouseMove, QPointF(to), QPointF(board.mapToGlobal(to)), Qt::NoButton, Qt::RightButton, modifiers);
    QApplication::sendEvent(&board, &move);
    QTest::mouseRelease(&board, Qt::RightButton, modifiers, to);
}

TEST(GuiBoard, DrawingsSnapToMovesAndBelongToTheUser) {
    using tempo::pgn::Drawing;
    using tempo::pgn::DrawingColor;
    tempo::gui::BoardWidget board;
    board.resize(480, 480);
    board.show();
    const auto position = tempo::core::standardRules().initialBoard();
    board.setBoard(position);
    board.setLegalMoves(position.legalMoves());
    const auto center = [&](Square square) { return board.squareRect(square).center(); };

    rightDrag(board, Square::G1, center(Square::F3));
    // No piece moves from a1 to b4, so the arrow ends on the nearest square on a line.
    rightDrag(board, Square::A1, center(Square::B4), Qt::ShiftModifier);
    rightDrag(board, Square::D4, center(Square::D4), Qt::AltModifier);
    rightDrag(board, Square::E4, center(Square::E4), Qt::ShiftModifier | Qt::AltModifier);
    ASSERT_EQ(board.drawings().size(), 4U);
    EXPECT_EQ(board.drawings()[0], (Drawing{DrawingColor::Green, Square::G1, Square::F3}));
    EXPECT_EQ(board.drawings()[1], (Drawing{DrawingColor::Red, Square::A1, Square::A4}));
    EXPECT_EQ(board.drawings()[2], (Drawing{DrawingColor::Blue, Square::D4, Square::D4}));
    EXPECT_EQ(board.drawings()[3], (Drawing{DrawingColor::Yellow, Square::E4, Square::E4}));

    // The same again removes it. Leaving the board cancels.
    rightDrag(board, Square::G1, center(Square::F3));
    rightDrag(board, Square::G1, QPoint(-30, 100));
    EXPECT_EQ(board.drawings().size(), 3U);

    // Taking a piece keeps them, a click on an empty square wipes the board clean.
    QTest::mouseClick(&board, Qt::LeftButton, Qt::NoModifier, center(Square::E2));
    EXPECT_EQ(board.drawings().size(), 3U);
    QTest::keyClick(&board, Qt::Key_Escape);
    QTest::mouseClick(&board, Qt::LeftButton, Qt::NoModifier, center(Square::E5));
    EXPECT_TRUE(board.drawings().empty());
}

struct ReviewedGame {
    tempo::gui::GameReview review;
    std::vector<tempo::match::MoveRecord> records;
};

/// A game with a score, and the best move, for each of its positions.
ReviewedGame reviewedGame(const std::vector<const char*>& sans, const std::vector<int>& scores, const std::vector<const char*>& best) {
    ReviewedGame game;
    auto board = tempo::core::standardRules().initialBoard();
    std::vector<tempo::core::Move> moves;
    for (const char* san : sans) {
        moves.push_back(tempo::core::moveFromSan(san, board).value());
        game.records.push_back({board.sideToMove(), moves.back(), san, {}, {}});
        board.makeMove(moves.back());
    }
    game.review = tempo::gui::GameReview(tempo::core::standardRules().initialBoard(), moves);
    for (std::size_t ply = 0; ply < scores.size(); ++ply) {
        game.review.setPosition(static_cast<int>(ply), {
            {SearchScoreKind::Centipawns, scores[ply]},
            {tempo::core::moveFromSan(best[ply], game.review.boards()[ply]).value()},
            {}});
    }
    return game;
}

// REQ-GUI-02e: a move is judged by the winning chances that it gives away.
TEST(GuiReview, MovesAreJudgedByLostWinningChances) {
    using tempo::gui::MoveRating;
    auto game = reviewedGame(
        {"e4", "f6", "d4", "g5"}, {30, 30, 150, 160, 900}, {"e4", "e5", "d4", "e6", "Qh5"});
    EXPECT_TRUE(game.review.isComplete());
    EXPECT_EQ(game.review.rating(1), MoveRating::Book);
    EXPECT_EQ(game.review.rating(2), MoveRating::Mistake);
    EXPECT_EQ(game.review.rating(3), MoveRating::Book);
    EXPECT_EQ(game.review.rating(4), MoveRating::Blunder);
    EXPECT_EQ(game.review.note(2), "Mistake. e5 was best.");
    EXPECT_EQ(game.review.betterLine(2), "1... e5");
    EXPECT_TRUE(game.review.note(1).isEmpty());

    const auto white = game.review.player(Color::White);
    const auto black = game.review.player(Color::Black);
    EXPECT_EQ(black.count(MoveRating::Mistake), 1);
    EXPECT_EQ(black.count(MoveRating::Blunder), 1);
    EXPECT_NEAR(*white.accuracy, 100.0, 0.1);
    EXPECT_LT(*black.accuracy, 60.0);

    // The same three pawns hardly matter when one side wins anyway.
    game = reviewedGame({"e4", "f6"}, {900, 900, 1200}, {"e4", "e5", "d4"});
    EXPECT_FALSE(tempo::gui::isBad(game.review.rating(2)));

    // Nothing is said about a move until both of its positions are known.
    game = reviewedGame({"e4", "f6"}, {30, 30}, {"e4", "e5"});
    EXPECT_EQ(game.review.rating(2), MoveRating::None);
    EXPECT_FALSE(game.review.player(Color::Black).accuracy.has_value());
    EXPECT_EQ(tempo::gui::GameReview().rating(1), MoveRating::None);
}

// REQ-GUI-02a, REQ-GUI-02e
TEST(GuiReview, TheMoveListHasNotesThatDoNotDisturbTheMoves) {
    const auto game = reviewedGame({"e4", "f6", "d4", "g5"}, {30, 30, 150, 160, 900}, {"e4", "e5", "d4", "e6", "Qh5"});
    tempo::gui::MoveListPanel panel;
    panel.resize(420, 500);
    panel.show();
    int selected = -1;
    QObject::connect(&panel, &tempo::gui::MoveListPanel::plySelected, &panel, [&](int ply) { selected = ply; });
    int node = -1;
    QObject::connect(&panel, &tempo::gui::MoveListPanel::nodeSelected, &panel, [&](int chosen) { node = chosen; });
    auto* text = panel.findChild<tempo::gui::MoveText*>();
    tempo::pgn::GameTree tree;
    tree.setGame(tempo::core::standardRules().initialBoard(), game.records);
    panel.setGame(tree, tree.kStart, {}, {}, true);
    EXPECT_EQ(text->plainText(), "1. e4 f6 2. d4 g5");

    panel.setGame(tree, tree.gameNode(2), game.review, {}, false);
    const QStringList lines = text->plainText().split('\n');
    ASSERT_EQ(lines.size(), 4);
    EXPECT_EQ(lines[0], "1. e4 f6?");
    EXPECT_TRUE(lines[1].startsWith("Mistake. e5 was best.")) << lines[1].toStdString();
    EXPECT_EQ(lines[2], "2. d4 g5??");
    QTest::mouseClick(text->viewport(), Qt::LeftButton, Qt::NoModifier, text->noteRect(2).center());
    EXPECT_EQ(selected, 1);
    QTest::mouseClick(text->viewport(), Qt::LeftButton, Qt::NoModifier, text->moveRect(tree.gameNode(4)).center());
    EXPECT_EQ(node, tree.gameNode(4));

    auto* graph = panel.findChild<tempo::gui::EvalGraph*>();
    QTest::mouseClick(graph, Qt::LeftButton, Qt::NoModifier, QPoint(graph->width() * 3 / 4, 10));
    EXPECT_EQ(selected, 3);
}

// REQ-GUI-02a: a variation stands under the move that it replaces, and a variation of it in brackets.
TEST(GuiMoveText, ShowsVariationsWhereTheyBelong) {
    const auto game = reviewedGame({"e4", "e5", "Nf3"}, {}, {});
    tempo::pgn::GameTree tree;
    tree.setGame(tempo::core::standardRules().initialBoard(), game.records);
    const auto play = [&](int from, const char* san) {
        return tree.add(from, tempo::core::moveFromSan(san, tree.node(from).board).value());
    };
    const int c5 = play(tree.gameNode(1), "c5");
    const int nf3 = play(c5, "Nf3");
    play(nf3, "d6");
    play(c5, "Nc3");
    play(tree.lastGameNode(), "Nc6");

    tempo::gui::MoveListPanel panel;
    panel.resize(300, 500);
    panel.show();
    auto* text = panel.findChild<tempo::gui::MoveText*>();
    panel.setGame(tree, tree.lastGameNode(), {}, {}, false);
    EXPECT_EQ(text->plainText(), "1. e4 e5\n1... c5 2. Nf3 (2. Nc3) 2... d6\n2. Nf3\n2... Nc6");
    EXPECT_TRUE(text->backRect().isEmpty());

    bool back = false;
    QObject::connect(&panel, &tempo::gui::MoveListPanel::backToGameRequested, &panel, [&] { back = true; });
    panel.setGame(tree, nf3, {}, {}, false);
    QTest::mouseClick(text->viewport(), Qt::LeftButton, Qt::NoModifier, text->backRect().center());
    EXPECT_TRUE(back);
    // The text stays inside the narrow panel.
    for (int node = 1; node <= 7; ++node) {
        EXPECT_FALSE(text->moveRect(node).isEmpty()) << node;
        EXPECT_LE(text->moveRect(node).right(), text->viewport()->width()) << node;
    }
}

/// The rating of a move, with the scores for White before and after it and after the second best move.
tempo::gui::MoveRating ratingOf(
    const char* fen, const char* san, const char* best, int before, int after, std::optional<int> second = {}) {
    const auto board = boardFrom(fen);
    const auto points = [](int value) { return SearchScore{SearchScoreKind::Centipawns, value}; };
    tempo::gui::ReviewedPosition first{points(before), {tempo::core::moveFromSan(best, board).value()}, {}};
    if (second.has_value()) {
        first.secondForWhite = points(*second);
    }
    return tempo::gui::rateMove(
        {board, tempo::core::moveFromSan(san, board).value(), first, {points(after), {}, {}}, nullptr, {}});
}

// REQ-GUI-02e: every move gets one of ten ratings.
TEST(GuiRating, EveryKindOfMove) {
    using tempo::gui::MoveRating;
    const char* const quiet = "4k3/pp3ppp/8/8/8/8/PP3PPP/R3K3 w - - 0 1";
    EXPECT_EQ(ratingOf(quiet, "Rd1", "Rd1", 20, 20), MoveRating::Best);
    EXPECT_EQ(ratingOf(quiet, "Rd1", "Rd1", 20, 20, 10), MoveRating::Best);
    EXPECT_EQ(ratingOf(quiet, "Rd1", "Rd1", 20, 20, -200), MoveRating::Great);
    EXPECT_EQ(ratingOf(quiet, "Rc1", "Rd1", 20, 10), MoveRating::Excellent);
    EXPECT_EQ(ratingOf(quiet, "Rc1", "Rd1", 20, -20), MoveRating::Good);
    EXPECT_EQ(ratingOf(quiet, "Rc1", "Rd1", 20, -60), MoveRating::Inaccuracy);
    EXPECT_EQ(ratingOf(quiet, "Rc1", "Rd1", 20, -110), MoveRating::Mistake);
    EXPECT_EQ(ratingOf(quiet, "Rc1", "Rd1", 20, -300), MoveRating::Blunder);
    EXPECT_EQ(ratingOf("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", "Nf3", "e4", 30, 25), MoveRating::Book);
    // The only legal move, however bad the position gets.
    EXPECT_EQ(ratingOf("7k/8/8/8/8/8/6r1/7K w - - 0 1", "Kxg2", "Kxg2", 0, -900), MoveRating::Forced);
}

// REQ-GUI-02e
TEST(GuiRating, ASacrificeIsARealOne) {
    using tempo::gui::MoveRating;
    // The queen sacrifice at the end of Morphy's opera game, and a simple exchange of queens.
    const char* const opera = "4kb1r/p2n1ppp/4q3/4p1B1/4P3/1Q6/PPP2PPP/2KR4 w k - 1 16";
    EXPECT_EQ(ratingOf(opera, "Qb8+", "Qb8+", 300, 300, 250), MoveRating::Brilliant);
    EXPECT_EQ(ratingOf(opera, "Qxe6+", "Qxe6+", 100, 100, 90), MoveRating::Best);
    // It is nothing special in a game that is won anyway, and a bad sacrifice is only a bad move.
    EXPECT_NE(ratingOf(opera, "Qb8+", "Qb8+", 1200, 1200, 1100), MoveRating::Brilliant);
    EXPECT_EQ(ratingOf(opera, "Qb8+", "Qxe6+", 100, -500), MoveRating::Blunder);

    const auto board = boardFrom("4k3/pp3ppp/8/3p4/8/2N5/PP3PPP/4K3 w - - 0 1");
    const auto offers = [&](const char* san) {
        return tempo::gui::isSacrifice(board, tempo::core::moveFromSan(san, board).value());
    };
    EXPECT_TRUE(offers("Ne4"));
    EXPECT_FALSE(offers("Nxd5"));
    EXPECT_FALSE(offers("Kd2"));
}

// REQ-GUI-02e, REQ-PGN-01c: the marks of a PGN file.
TEST(GuiRating, MarksHaveTheNumbersOfPgnFiles) {
    using tempo::gui::MoveRating;
    for (const MoveRating mark : tempo::gui::kUserMarks) {
        EXPECT_EQ(tempo::gui::ratingFromNag(tempo::gui::nagFor(mark)), mark);
        EXPECT_FALSE(tempo::gui::ratingPixmap(mark, 20, 2.0).isNull());
    }
    EXPECT_EQ(tempo::gui::nagFor(MoveRating::Blunder), 4);
    EXPECT_EQ(tempo::gui::markName(MoveRating::Inaccuracy), "Doubtful");
    EXPECT_EQ(tempo::gui::ratingFromNag(14), MoveRating::None);
}

// REQ-GUI-02e: the numbers of a side lead to its moves.
TEST(GuiReview, TheReviewTabCountsTheMoves) {
    using tempo::gui::MoveRating;
    const auto game = reviewedGame({"e4", "f6", "d4", "g5"}, {30, 30, 150, 160, 900}, {"e4", "e5", "d4", "e6", "Qh5"});
    tempo::gui::ReviewPanel panel;
    panel.resize(420, 640);
    panel.setPlayers("Anna", "Ben");
    panel.setReview(game.review, {}, false);
    panel.show();
    EXPECT_EQ(panel.countText(Color::White, MoveRating::Book), "2");
    EXPECT_EQ(panel.countText(Color::Black, MoveRating::Mistake), "1");
    EXPECT_EQ(panel.countText(Color::Black, MoveRating::Blunder), "1");
    EXPECT_EQ(panel.countText(Color::White, MoveRating::Blunder), "0");

    int shown = -1;
    QObject::connect(&panel, &tempo::gui::ReviewPanel::plySelected, &panel, [&](int ply) {
        shown = ply;
        panel.setCurrentPly(ply);
    });
    const auto click = [&](const QString& name) {
        for (QToolButton* button : panel.findChildren<QToolButton*>()) {
            if (button->accessibleName().contains(name)) {
                button->click();
                return;
            }
        }
        ADD_FAILURE() << name.toStdString();
    };
    click("Book moves of White");
    EXPECT_EQ(shown, 1);
    click("Book moves of White");
    EXPECT_EQ(shown, 3);
    click("Book moves of White");
    EXPECT_EQ(shown, 1);
}

// REQ-GUI-02a: letters become small pieces, and only where they mean pieces.
TEST(GuiChessText, PiecesAreDrawn) {
    const QFont font;
    EXPECT_NE(tempo::gui::chessTextWidth(font, "Nxe5"), QFontMetricsF(font).horizontalAdvance("Nxe5"));
    EXPECT_NEAR(tempo::gui::chessTextWidth(font, "Notes"), QFontMetricsF(font).horizontalAdvance("Notes"), 0.5);
    EXPECT_GT(tempo::gui::wrappedChessText(font, "1. e4 e5 2. Nf3 Nc6 3. Bc4 Bc5", 90).size(), 1);
    EXPECT_LE(tempo::gui::chessTextWidth(font, tempo::gui::elidedChessText(font, "1. e4 e5 2. Nf3 Nc6", 70)), 70);
}

// REQ-GUI-02e: the score is a number too, always the advantage of the better side.
TEST(GuiEvalBar, ShowsTheSizeOfTheAdvantage) {
    tempo::gui::EvalBar bar;
    EXPECT_EQ(bar.text(), "");
    bar.setScore({SearchScoreKind::Centipawns, -131});
    EXPECT_EQ(bar.text(), "1.3");
    bar.setScore({SearchScoreKind::Mate, 4});
    EXPECT_EQ(bar.text(), "M4");
    // Nobody has to find a mate that is on the board.
    bar.setResult(Color::Black);
    EXPECT_EQ(bar.text(), "0-1");
    EXPECT_EQ(bar.share(), 0.0);
    bar.setResult(std::nullopt);
    EXPECT_EQ(bar.share(), 0.5);
    bar.clearScore();
    EXPECT_EQ(bar.text(), "");
}

// REQ-GUI-02e: the player finds the better moves, with the engine as the judge.
TEST(GuiPractice, AsksForABetterMoveUntilOneIsFound) {
    using tempo::gui::Practice;
    const auto game = reviewedGame({"e4", "f6", "d4", "g5"}, {30, 30, 150, 160, 900}, {"e4", "e5", "d4", "e6", "Qh5"});
    EXPECT_TRUE(Practice::mistakes(game.review, Color::White).empty());
    EXPECT_EQ(Practice::mistakes(game.review, Color::Black), (std::vector<int>{2, 4}));

    Practice practice(game.review, Color::Black);
    const auto move = [&](const char* san) {
        return tempo::core::moveFromSan(san, game.review.boards()[static_cast<std::size_t>(practice.ply())]).value();
    };
    const auto score = [](int value) { return SearchScore{SearchScoreKind::Centipawns, value}; };
    EXPECT_EQ(practice.title(), "Mistake 1 of 2");
    EXPECT_EQ(practice.text(), "Black played 1... f6. Find a better move for Black on the board.");
    practice.giveHint();
    EXPECT_TRUE(practice.text().endsWith("Hint: look at the pawn on e7."));

    practice.tryMove(move("f6"));
    EXPECT_EQ(practice.step(), Practice::Step::Asking);
    practice.tryMove(move("g5"));
    EXPECT_EQ(practice.step(), Practice::Step::Checking);
    practice.next();
    EXPECT_EQ(practice.ply(), 1);
    practice.judge(score(200));
    EXPECT_EQ(practice.step(), Practice::Step::Asking);
    EXPECT_FALSE(practice.triedMove().has_value());
    practice.tryMove(move("c5"));
    practice.judge(score(40));
    EXPECT_EQ(practice.step(), Practice::Step::Solved);
    EXPECT_EQ(practice.board().pieceAt(Square::C5).type, tempo::core::PieceType::Pawn);

    practice.next();
    EXPECT_EQ(practice.ply(), 3);
    practice.showAnswer();
    EXPECT_EQ(practice.step(), Practice::Step::AnswerShown);
    EXPECT_FALSE(practice.hasNext());
    EXPECT_TRUE(practice.text().startsWith("e6 was best."));
    EXPECT_TRUE(practice.text().endsWith("You solved 1 of 2."));

    Practice direct(game.review, Color::Black);
    direct.tryMove(tempo::core::moveFromSan("e6", game.review.boards()[1]).value());
    direct.judge(score(30));
    direct.next();
    direct.tryMove(move("e6"));
    EXPECT_EQ(direct.step(), Practice::Step::Solved);
    EXPECT_TRUE(direct.text().startsWith("Correct!"));
}

// REQ-GUI-02e, NFR-04
TEST(GuiReviewWorker, ChecksEveryPositionAndCanBeStopped) {
    tempo::gui::registerGuiMetaTypes();
    const auto game = reviewedGame({"f3", "e5", "g4", "Qh4#"}, {}, {});
    WorkerThread<tempo::gui::ReviewWorker> thread;
    QObject receiver;
    tempo::gui::GameReview result = game.review;
    QString problem;
    QObject::connect(thread.worker, &tempo::gui::ReviewWorker::positionReviewed, &receiver,
        [&](quint64, int ply, const tempo::gui::ReviewedPosition& position) { result.setPosition(ply, position); });
    QObject::connect(thread.worker, &tempo::gui::ReviewWorker::failed, &receiver,
        [&](quint64, const QString& message) { problem = message; });
    const auto start = [&](const tempo::engine::EngineDefinition& engine) {
        tempo::gui::ReviewRequest request{thread.worker->beginNext(), engine, game.review, {}, {}};
        QMetaObject::invokeMethod(
            thread.worker, "review", Qt::QueuedConnection, Q_ARG(tempo::gui::ReviewRequest, request));
    };
    auto engine = thinkingEngine();
    engine.arguments = {"uci", "deterministic"};
    start(engine);
    ASSERT_TRUE(QTest::qWaitFor([&] { return result.isComplete(); }, 5000)) << problem.toStdString();
    EXPECT_EQ(result.position(4)->scoreForWhite.kind, SearchScoreKind::Mate);
    EXPECT_LT(result.position(4)->scoreForWhite.value, 0);
    EXPECT_TRUE(result.position(4)->bestLine.empty());
    EXPECT_FALSE(result.position(0)->bestLine.empty());

    start(engineNamed("Missing"));
    EXPECT_TRUE(QTest::qWaitFor([&] { return !problem.isEmpty(); }, 5000));

    // This engine never answers by itself.
    result = game.review;
    start(thinkingEngine());
    ASSERT_TRUE(QTest::qWaitFor([&] { return result.checkedPositions() > 0; }, 5000));
    thread.worker->beginNext();
}

// REQ-GUI-02a, REQ-GUI-02b
TEST(GuiMainWindow, MovesOfTheFreeBoardCanBeTakenBack) {
#ifdef Q_OS_LINUX
    tempo::gui::MainWindow window;
    auto* board = window.findChild<tempo::gui::BoardStage*>()->board();
    auto* moves = window.findChild<tempo::gui::MoveText*>();
    QAction* takeBack = nullptr;
    for (QAction* action : window.findChildren<QAction*>()) {
        if (action->text() == "Take Back Move") {
            takeBack = action;
        }
    }
    ASSERT_NE(takeBack, nullptr);
    EXPECT_FALSE(takeBack->isEnabled());

    auto position = tempo::core::standardRules().initialBoard();
    for (const char* san : {"e4", "e5", "Nf3"}) {
        const auto move = tempo::core::moveFromSan(san, position);
        ASSERT_TRUE(move.hasValue());
        position.makeMove(move.value());
        emit board->moveRequested(move.value(), false);
    }
    EXPECT_EQ(moves->plainText(), "1. e4 e5 2. Nf3");

    // The name of the opening follows the shown position.
    const auto* opening = window.findChild<tempo::gui::OpeningLabel*>();
    ASSERT_NE(opening, nullptr);
    EXPECT_EQ(opening->toolTip(), "C40 King's Knight Opening");

    // What is drawn on a position is there again when the user comes back to it.
    board->resize(480, 480);
    rightDrag(*board, Square::D2, board->squareRect(Square::D4).center());
    ASSERT_EQ(board->drawings().size(), 1U);
    QAction* previous = nullptr;
    QAction* last = nullptr;
    for (QAction* action : window.findChildren<QAction*>()) {
        previous = action->text() == "Previous" ? action : previous;
        last = action->text().startsWith("Last") ? action : last;
    }
    ASSERT_NE(previous, nullptr);
    ASSERT_NE(last, nullptr);
    previous->trigger();
    EXPECT_EQ(opening->toolTip(), "C20 King's Pawn Game");
    EXPECT_TRUE(board->drawings().empty());
    last->trigger();
    EXPECT_EQ(board->drawings().size(), 1U);

    takeBack->trigger();
    EXPECT_EQ(moves->plainText(), "1. e4 e5");
    takeBack->trigger();
    EXPECT_EQ(moves->plainText(), "1. e4");
    takeBack->trigger();
    EXPECT_EQ(moves->plainText(), "");
    EXPECT_TRUE(opening->isHidden());
    EXPECT_FALSE(takeBack->isEnabled());
#else
    GTEST_SKIP() << "The window would read the settings of the person who runs the tests.";
#endif
}

// REQ-GUI-02a, REQ-GUI-02b: other moves can be tried from any point, and the game stays as it is.
TEST(GuiMainWindow, OtherMovesAreVariations) {
#ifdef Q_OS_LINUX
    tempo::gui::MainWindow window;
    auto* board = window.findChild<tempo::gui::BoardStage*>()->board();
    auto* moves = window.findChild<tempo::gui::MoveText*>();
    const auto trigger = [&](const QString& text) {
        for (QAction* action : window.findChildren<QAction*>()) {
            if (action->text() == text) {
                action->trigger();
                return;
            }
        }
        ADD_FAILURE() << "No action " << text.toStdString();
    };
    const auto play = [&](const std::vector<const char*>& before, const char* san) {
        auto position = tempo::core::standardRules().initialBoard();
        for (const char* move : before) {
            position.makeMove(tempo::core::moveFromSan(move, position).value());
        }
        emit board->moveRequested(tempo::core::moveFromSan(san, position).value(), false);
    };
    play({}, "e4");
    play({"e4"}, "e5");
    play({"e4", "e5"}, "Nf3");
    trigger("Previous");
    trigger("Previous");
    play({"e4"}, "c5");
    play({"e4", "c5"}, "Nc3");
    EXPECT_EQ(moves->plainText(), "1. e4 e5\n1... c5 2. Nc3\n2. Nf3");

    // The same move again goes to the one that is there.
    trigger("Previous");
    play({"e4", "c5"}, "Nc3");
    EXPECT_EQ(moves->plainText(), "1. e4 e5\n1... c5 2. Nc3\n2. Nf3");
    const int tried = moves->currentNode();
    emit moves->backClicked();
    EXPECT_NE(moves->currentNode(), tried);
    // The move of the game goes back into the game.
    play({"e4"}, "e5");
    trigger("Last");
    play({"e4", "e5", "Nf3"}, "Nc6");
    EXPECT_EQ(moves->plainText(), "1. e4 e5\n1... c5 2. Nc3\n2. Nf3 Nc6");

    // A variation can become the game, and the old moves stay.
    auto* panel = window.findChild<tempo::gui::MoveListPanel*>();
    emit panel->promotionRequested(tried);
    EXPECT_EQ(moves->plainText(), "1. e4 c5\n1... e5 2. Nf3 Nc6\n2. Nc3");

    // Taking back in a variation takes only its last move.
    emit moves->moveClicked(tried);
    trigger("Previous");
    play({"e4", "c5"}, "c3");
    EXPECT_TRUE(moves->plainText().endsWith("\n2. c3")) << moves->plainText().toStdString();
    trigger("Take Back Move");
    EXPECT_EQ(moves->plainText(), "1. e4 c5\n1... e5 2. Nf3 Nc6\n2. Nc3");
#else
    GTEST_SKIP() << "The window would read the settings of the person who runs the tests.";
#endif
}

[[maybe_unused]] void triggerAction(const QWidget& window, const QString& text) {
    for (QAction* action : window.findChildren<QAction*>()) {
        if (action->text().remove("...") == text) {
            EXPECT_TRUE(action->isEnabled()) << text.toStdString();
            action->trigger();
            return;
        }
    }
    ADD_FAILURE() << "No action " << text.toStdString();
}

/// Presses a button of the dialog that opens next, however long that takes.
[[maybe_unused]] void answerNextDialog(QWidget& window, const QString& button) {
    auto* timer = new QTimer(&window);
    QObject::connect(timer, &QTimer::timeout, timer, [timer, button] {
        const QWidget* dialog = QApplication::activeModalWidget();
        if (dialog == nullptr) {
            return;
        }
        timer->deleteLater();
        for (QPushButton* candidate : dialog->findChildren<QPushButton*>()) {
            if (candidate->text().remove('&') == button) {
                candidate->click();
                return;
            }
        }
        ADD_FAILURE() << "No button " << button.toStdString();
    });
    timer->start(5);
}

/// Plays these moves on the board, from the first position.
[[maybe_unused]] void playOn(tempo::gui::BoardWidget& board, const std::vector<const char*>& before, const std::vector<const char*>& sans) {
    auto position = tempo::core::standardRules().initialBoard();
    for (const char* san : before) {
        position.makeMove(tempo::core::moveFromSan(san, position).value());
    }
    for (const char* san : sans) {
        const auto move = tempo::core::moveFromSan(san, position).value();
        emit board.moveRequested(move, false);
        position.makeMove(move);
    }
}

/// The path of a database without games. Tests that ran before in this process may have left some.
[[maybe_unused]] QString emptyDatabase() {
    const QString path = tempo::gui::databasePath(*tempo::engine::openSettings());
    for (const char* ending : {"", "-wal", "-shm"}) {
        QFile::remove(path + ending);
    }
    return path;
}

// REQ-DB-01a: a game that was played is saved by itself, and comes back with everything that was tried in it.
TEST(GuiDatabase, GamesAreSavedAndOpenedAgain) {
#ifdef Q_OS_LINUX
    const QString path = emptyDatabase();
    {
        tempo::gui::MainWindow window;
        window.show();
        auto* board = window.findChild<tempo::gui::BoardStage*>()->board();
        const auto* moves = window.findChild<tempo::gui::MoveText*>();
        answerNextDialog(window, "Start Game");
        triggerAction(window, "New Game");
        playOn(*board, {}, {"f3", "e5", "g4"});
        tempo::db::GameDatabase database(path);
        ASSERT_TRUE(database.open()) << database.error().toStdString();
        EXPECT_EQ(database.count(), 0);
        // Nobody plays faster than the game takes the moves in.
        QTest::qWait(100);
        answerNextDialog(window, "Close");
        playOn(*board, {"f3", "e5", "g4"}, {"Qh4#"});
        ASSERT_TRUE(QTest::qWaitFor([&] { return database.count() == 1; }, 5000));
        // The end is told once, so nothing waits for a second answer.
        QTest::qWait(100);
        EXPECT_EQ(database.find({}, 1).front().result, "0-1");

        // What is tried afterwards is saved too, at the latest when the window closes.
        triggerAction(window, "Previous");
        playOn(*board, {"f3", "e5", "g4"}, {"d5"});
        EXPECT_TRUE(moves->plainText().contains("2... d5"));
        EXPECT_TRUE(window.close());

        // Free boards are only saved on request.
        triggerAction(window, "New Free Board");
        playOn(*board, {}, {"d4"});
        EXPECT_EQ(database.count(), 1);
        triggerAction(window, "Save to Database");
        EXPECT_EQ(database.count(), 2);
        const tempo::db::GameInfo saved = database.find({}, 1).front();
        EXPECT_EQ(saved.plies, 1);
        EXPECT_EQ(saved.result, "*");
        ASSERT_TRUE(database.remove({saved.id}));
    }

    tempo::gui::MainWindow window;
    window.show();
    triggerAction(window, "Games Database");
    auto* dialog = window.findChild<tempo::gui::DatabaseDialog*>();
    ASSERT_NE(dialog, nullptr);
    auto* table = dialog->findChild<QTableView*>();
    ASSERT_EQ(table->model()->rowCount(), 1);
    table->selectRow(0);
    for (QPushButton* button : dialog->findChildren<QPushButton*>()) {
        if (button->text() == "Open") {
            button->click();
        }
    }
    EXPECT_FALSE(dialog->isVisible());
    const auto* moves = window.findChild<tempo::gui::MoveText*>();
    EXPECT_EQ(moves->plainText(), "1. f3 e5 2. g4 Qh4#\n2... d5");
#else
    GTEST_SKIP() << "The window would read the settings of the person who runs the tests.";
#endif
}

// REQ-GUI-02g: notes and marks for every move, saved with the game.
TEST(GuiNotes, AreWrittenMarkedAndSaved) {
#ifdef Q_OS_LINUX
    using tempo::gui::MoveRating;
    const QString path = emptyDatabase();
    tempo::gui::MainWindow window;
    window.show();
    auto* board = window.findChild<tempo::gui::BoardStage*>()->board();
    auto* notes = window.findChild<tempo::gui::NotesPanel*>();
    const auto* moves = window.findChild<tempo::gui::MoveText*>();
    ASSERT_NE(notes, nullptr);
    window.findChild<tempo::gui::AnalysisPanel*>()->showTab(tempo::gui::AnalysisPanel::Tab::Notes);
    playOn(*board, {}, {"e4", "e5", "Nf3"});
    EXPECT_EQ(notes->list()->count(), 0);

    notes->editor()->setPlainText("Attacks e5 {at once}");
    triggerAction(window, "Good  !");
    EXPECT_EQ(notes->list()->plainText(), "2. Nf3! Attacks e5 (at once)");
    EXPECT_EQ(moves->plainText(), "1. e4 e5 2. Nf3!\nAttacks e5 (at once)");

    // Every position has its own note, and a click in the list goes there.
    triggerAction(window, "Previous");
    EXPECT_EQ(notes->editor()->toPlainText(), "");
    triggerAction(window, "Blunder  ??");
    EXPECT_EQ(notes->list()->plainText(), "1... e5??\n2. Nf3! Attacks e5 (at once)");
    triggerAction(window, "Blunder  ??");
    EXPECT_EQ(notes->list()->count(), 1);
    QTest::mouseClick(notes->list(), Qt::LeftButton, Qt::NoModifier, notes->list()->noteRect(0).center());
    EXPECT_EQ(notes->editor()->toPlainText(), "Attacks e5 (at once)");

    // The words stay as they are typed, also when the game is refreshed in between.
    window.activateWindow();
    notes->editor()->setFocus();
    ASSERT_TRUE(QTest::qWaitFor([&] { return notes->editor()->hasFocus(); }, 2000));
    notes->editor()->clear();
    QTest::keyClicks(notes->editor(), "3 is a key ");
    EXPECT_EQ(notes->editor()->toPlainText(), "3 is a key ");
    EXPECT_EQ(notes->list()->plainText(), "2. Nf3! 3 is a key");

    triggerAction(window, "Save to Database");
    QTest::keyClicks(notes->editor(), "too");
    QTest::keyClick(notes->editor(), Qt::Key_Escape);
    EXPECT_FALSE(notes->editor()->hasFocus());
    tempo::db::GameDatabase database(path);
    ASSERT_TRUE(database.open());
    const auto saved = [&] { return tempo::pgn::write(database.load(database.find({}, 1).front().id)->game); };
    EXPECT_TRUE(QTest::qWaitFor([&] { return saved().find("Nf3 $1 {3 is a key too}") != std::string::npos; }, 4000)) << saved();
    window.close();
#else
    GTEST_SKIP() << "The window would read the settings of the person who runs the tests.";
#endif
}

// REQ-GUI-02g, REQ-PGN-01a: who played, when and where.
TEST(GuiNotes, TheDetailsOfAGameAreWrittenDown) {
    tempo::gui::GameTab tab;
    tab.request.white.name = "Anna";
    tab.date = "2026.12.28";
    EXPECT_EQ(tab.tag("White"), "Anna");
    EXPECT_EQ(tab.tag("Event"), "Casual Game");
    EXPECT_EQ(tab.tag("Date"), "2026.12.28");
    EXPECT_EQ(tab.tag("Result"), "*");
    tab.setTag("Event", "Club");
    tab.setTag("Date", " ");
    EXPECT_EQ(tab.tag("Event"), "Club");
    EXPECT_EQ(tab.tag("Date"), "");

    const tempo::gui::GameDetailsDialog dialog({"Anna", "Ben", "1/2-1/2", "Club", "2026.12.28", "Home"}, true);
    EXPECT_EQ(dialog.details().result, "1/2-1/2");
    EXPECT_EQ(dialog.details().date, "2026.12.28");
    for (QLineEdit* edit : dialog.findChildren<QLineEdit*>()) {
        if (edit->accessibleName() == "Date") {
            const QPushButton* save = dialog.findChildren<QPushButton*>().back();
            edit->setText("28 December");
            EXPECT_FALSE(save->isEnabled());
            edit->setText("2026.??.??");
            EXPECT_TRUE(save->isEnabled());
        }
    }
}

// REQ-GUI-02a, REQ-GUI-02e: the end of the game is not the end of its variations.
TEST(GuiVariations, TheStatusFollowsTheBoard) {
#ifdef Q_OS_LINUX
    tempo::gui::MainWindow window;
    window.show();
    auto* board = window.findChild<tempo::gui::BoardStage*>()->board();
    const auto shows = [&](const QString& text) {
        const QList<QLabel*> labels = window.statusBar()->findChildren<QLabel*>();
        return std::any_of(labels.begin(), labels.end(), [&](const QLabel* label) { return label->text() == text; });
    };
    answerNextDialog(window, "Start Game");
    triggerAction(window, "New Game");
    playOn(*board, {}, {"f3", "e5", "g4"});
    QTest::qWait(100);
    answerNextDialog(window, "Close");
    playOn(*board, {"f3", "e5", "g4"}, {"Qh4#"});
    ASSERT_TRUE(QTest::qWaitFor([&] { return shows("Black wins by checkmate"); }, 5000));
    triggerAction(window, "Previous");
    EXPECT_TRUE(shows("Black wins by checkmate"));
    playOn(*board, {"f3", "e5", "g4"}, {"d5"});
    EXPECT_TRUE(shows("Variation, White to move"));
#else
    GTEST_SKIP() << "The window would read the settings of the person who runs the tests.";
#endif
}

// REQ-GUI-02h: what was played from a position, from the games of the database.
TEST(GuiOpenings, ShowsTheMovesOfTheDatabase) {
#ifdef Q_OS_LINUX
    using tempo::gui::OpeningsPanel;
    const QString path = emptyDatabase();
    {
        tempo::db::GameDatabase database(path);
        ASSERT_TRUE(database.open());
        const qint64 before = database.version();
        const auto games = tempo::pgn::parse(
            "[White \"Anna\"]\n[Black \"Ben\"]\n[Date \"2026.12.27\"]\n[Result \"1-0\"]\n\n1. e4 e5 2. Nf3 1-0\n\n"
            "[White \"Ben\"]\n[Black \"Anna\"]\n[Date \"2026.12.28\"]\n[Result \"0-1\"]\n\n1. e4 c5 0-1\n\n"
            "[White \"Ben\"]\n[Black \"Clara\"]\n[Date \"2026.12.26\"]\n[Result \"*\"]\n\n1. d4 *\n");
        ASSERT_TRUE(games.hasValue());
        for (const auto& game : games.value()) {
            ASSERT_TRUE(database.add(game).has_value());
        }
        EXPECT_NE(database.version(), before);
    }
    tempo::gui::MainWindow window;
    window.show();
    auto* board = window.findChild<tempo::gui::BoardStage*>()->board();
    auto* panel = window.findChild<OpeningsPanel*>();
    ASSERT_NE(panel, nullptr);
    window.findChild<tempo::gui::AnalysisPanel*>()->showTab(tempo::gui::AnalysisPanel::Tab::Openings);
    EXPECT_EQ(panel->moves()->plainText(),
        "e4, King's Pawn Game, 2 games: 50% White, 0% draws, 50% Black\nd4, Queen's Pawn Game, 1 game");
    ASSERT_EQ(panel->newestGames()->games().size(), 3U);
    EXPECT_EQ(panel->newestGames()->games().front().black, "Anna");

    // The rows get their places when the window is laid out.
    QTest::qWait(50);
    // A click on a move plays it, and the list follows the board.
    QTest::mouseClick(panel->moves(), Qt::LeftButton, Qt::NoModifier, panel->moves()->rowRect(0).center());
    EXPECT_EQ(panel->moves()->plainText(),
        "c5, Sicilian Defense, 1 game: 0% White, 0% draws, 100% Black\n"
        "e5, King's Pawn Game, 1 game: 100% White, 0% draws, 0% Black");
    // The next move of the game is not played yet, so nothing went on from the last position.
    playOn(*board, {"e4"}, {"e5", "Nf3", "Nc6", "Bc4"});
    EXPECT_TRUE(panel->moves()->moves().empty());
    panel->setSource(OpeningsPanel::Source::NamedOpenings);
    EXPECT_TRUE(panel->moves()->plainText().contains("Bc5, Giuoco Piano, 0 games")) << panel->moves()->plainText().toStdString();
    EXPECT_TRUE(panel->moves()->plainText().contains("Nf6, Two Knights Defense"));
    panel->setSource(OpeningsPanel::Source::MyGames);
    QTest::keyClick(panel->moves(), Qt::Key_Return);

    // A game that is saved in the meantime counts at once.
    triggerAction(window, "First");
    triggerAction(window, "Save to Database");
    EXPECT_TRUE(panel->moves()->plainText().startsWith("e4, King's Pawn Game, 3 games")) << panel->moves()->plainText().toStdString();

    // A click on a game opens it in a tab.
    QTest::qWait(50);
    QTest::mouseClick(panel->newestGames(), Qt::LeftButton, Qt::NoModifier, panel->newestGames()->rowRect(1).center());
    EXPECT_NE(window.findChild<tempo::gui::MoveText*>()->plainText().indexOf("1. e4"), -1);
#else
    GTEST_SKIP() << "The window would read the settings of the person who runs the tests.";
#endif
}

// REQ-GUI-02h, REQ-GUI-02e: the scores of the list come from an engine that looks at positions beside a game.
TEST(GuiOpenings, AnEngineScoresPositionsWithoutAGame) {
    tempo::gui::ReviewWorker worker;
    QStringList scores;
    QObject::connect(&worker, &tempo::gui::ReviewWorker::variationReviewed, &worker,
        [&](quint64, int row, const tempo::gui::ReviewedPosition& position) {
            scores.push_back(QString::number(row) + ' ' + tempo::gui::shortScore(position.scoreForWhite));
        });
    tempo::gui::ReviewRequest request;
    request.id = worker.beginNext();
    request.engine = thinkingEngine();
    request.engine.arguments = {"uci"};
    request.moveTimeMs = 10;
    tempo::core::Board mate = tempo::core::standardRules().initialBoard();
    for (const char* san : {"f3", "e5", "g4", "Qh4#"}) {
        mate.makeMove(tempo::core::moveFromSan(san, mate).value());
    }
    request.variations.push_back({0, tempo::core::standardRules().initialBoard(), {}});
    request.variations.push_back({1, mate, {}});
    worker.review(request);
    ASSERT_EQ(scores.size(), 2);
    EXPECT_TRUE(scores.back().startsWith("1 ")) << scores.back().toStdString();
}

// REQ-DB-01a, REQ-GUI-02e: a review survives the database.
TEST(GuiDatabase, KeepsTheReviewOfAGame) {
    using tempo::gui::MoveRating;
    const auto game = reviewedGame({"e4", "f6", "d4", "g5"}, {30, 30, 150, 160, 900}, {"e4", "e5", "d4", "e6", "Qh5"});
    const auto newTab = [&] {
        tempo::gui::GameTab tab;
        tab.request.startPosition.board = tempo::core::standardRules().initialBoard();
        tab.state.snapshot.moves = game.records;
        tab.syncTree();
        const int start = tab.tree.kStart;
        tab.tree.add(start, tempo::core::moveFromSan("c4", tab.tree.node(start).board).value());
        return tab;
    };
    tempo::gui::GameTab tab = newTab();
    EXPECT_TRUE(tempo::gui::storedReview(tab).isEmpty());
    tab.review = game.review;
    const int tried = tab.tree.triedNodes().front();
    tab.setEvaluation(tried, {{SearchScoreKind::Centipawns, -20}, {}, SearchScore{SearchScoreKind::Mate, -3}});
    EXPECT_EQ(tab.ratingAt(tried), MoveRating::Book);

    tempo::gui::GameTab opened = newTab();
    tempo::gui::restoreReview(opened, tempo::gui::storedReview(tab));
    ASSERT_TRUE(opened.review.isComplete());
    EXPECT_EQ(opened.review.rating(4), MoveRating::Blunder);
    EXPECT_EQ(opened.review.betterLine(2), "1... e5");
    EXPECT_EQ(opened.ratingAt(tried), MoveRating::Book);
    EXPECT_EQ(opened.evaluationAt(tried)->secondForWhite->value, -3);
    // The review of another game does no harm.
    opened = {};
    tempo::gui::restoreReview(opened, tempo::gui::storedReview(tab));
    EXPECT_TRUE(opened.review.isEmpty());
}

// REQ-DB-01b, REQ-DB-01d
TEST(GuiDatabase, TheListIsSearchedAndFilledFromFiles) {
    QTemporaryDir folder;
    QFile file(folder.filePath("two.pgn"));
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write("[Event \"Club\"]\n[Date \"2026.12.28\"]\n[White \"Anna\"]\n[Black \"Ben\"]\n[Result \"1-0\"]\n\n1. e4 e5 1-0\n\n"
               "[Event \"Club\"]\n[Date \"2026.??.??\"]\n[White \"Ben\"]\n[Black \"Carl\"]\n[Result \"1/2-1/2\"]\n\n1. d4 d5 1/2-1/2\n");
    file.close();
    tempo::db::GameDatabase database(folder.filePath("games.db"));
    ASSERT_TRUE(database.open());
    tempo::gui::DatabaseDialog dialog(database);
    dialog.show();
    const auto* model = dialog.findChild<tempo::gui::GameListModel*>();
    EXPECT_EQ(model->rowCount(), 0);
    dialog.import({file.fileName(), folder.filePath("missing.pgn")});
    EXPECT_TRUE(dialog.isImporting());
    ASSERT_TRUE(QTest::qWaitFor([&] { return !dialog.isImporting(); }, 5000));
    ASSERT_EQ(model->rowCount(), 2);
    const auto text = [&](int row, int column) { return model->data(model->index(row, column), Qt::DisplayRole).toString(); };
    EXPECT_EQ(text(0, tempo::gui::GameListModel::Date), "28 Dec 2026");
    EXPECT_EQ(text(1, tempo::gui::GameListModel::Date), "2026");
    EXPECT_EQ(text(1, tempo::gui::GameListModel::Result), QString::fromUtf8("½–½"));

    dialog.findChild<QLineEdit*>()->setText("carl");
    EXPECT_TRUE(QTest::qWaitFor([&] { return model->rowCount() == 1; }, 2000));
    dialog.findChild<QComboBox*>()->setCurrentIndex(1);
    EXPECT_EQ(model->rowCount(), 0);
    dialog.findChild<QComboBox*>()->setCurrentIndex(2);
    EXPECT_EQ(model->rowCount(), 1);
    dialog.findChild<QLineEdit*>()->clear();
    auto board = tempo::core::standardRules().initialBoard();
    board.makeMove(tempo::core::moveFromSan("e4", board).value());
    dialog.findChild<QComboBox*>()->setCurrentIndex(0);
    dialog.setPosition(board);
    EXPECT_EQ(model->rowCount(), 1);
    dialog.setPosition(std::nullopt);
    EXPECT_EQ(model->rowCount(), 2);
}

// REQ-DB-01d, REQ-DB-01e: many files at once go in, and the games come out again.
TEST(GuiDatabase, AFolderIsImportedAndGamesAreExported) {
    QTemporaryDir folder;
    ASSERT_TRUE(QDir(folder.path()).mkpath("pgn/older"));
    const auto write = [&](const QString& name, const QByteArray& white) {
        QFile file(folder.filePath(name));
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        file.write("[Date \"2026.12.28\"]\n[White \"" + white + "\"]\n[Black \"Ben\"]\n[Result \"1-0\"]\n\n1. e4 e5 1-0\n");
    };
    write("pgn/one.pgn", "Anna");
    write("pgn/two.PGN", "Carl");
    write("pgn/older/three.pgn", "Dora");
    write("pgn/notes.txt", "Nobody");
    tempo::db::GameDatabase database(folder.filePath("games.db"));
    ASSERT_TRUE(database.open());
    tempo::gui::DatabaseDialog dialog(database);
    dialog.show();
    QMimeData dragged;
    dragged.setUrls({QUrl::fromLocalFile(folder.filePath("pgn")), QUrl::fromLocalFile(folder.filePath("pgn/notes.txt"))});
    QDragEnterEvent enter(QPointF(5, 5), Qt::CopyAction, &dragged, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&dialog, &enter);
    EXPECT_TRUE(enter.isAccepted());
    QDropEvent drop(QPointF(5, 5), Qt::CopyAction, &dragged, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&dialog, &drop);
    ASSERT_TRUE(dialog.isImporting());
    ASSERT_TRUE(QTest::qWaitFor([&] { return !dialog.isImporting(); }, 5000));
    EXPECT_EQ(database.count(), 3);

    const auto exported = [&](bool onlySelected) {
        const QString path = folder.filePath("out.pgn");
        dialog.exportGames(path, onlySelected);
        QFile file(path);
        EXPECT_TRUE(file.open(QIODevice::ReadOnly));
        return tempo::pgn::readFile(file.readAll().toStdString()).games.size();
    };
    EXPECT_EQ(exported(false), 3U);
    auto* table = dialog.findChild<QTableView*>();
    table->selectionModel()->select(table->model()->index(0, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    EXPECT_EQ(exported(true), 1U);
    // Only what the search shows
    dialog.findChild<QLineEdit*>()->setText("dora");
    ASSERT_TRUE(QTest::qWaitFor([&] { return table->model()->rowCount() == 1; }, 2000));
    EXPECT_EQ(exported(false), 1U);
    // A place where nothing can be written is an error, not a crash.
    answerNextDialog(dialog, "OK");
    dialog.exportGames(folder.filePath("missing/out.pgn"), false);
}

// A name without ".pgn" must not replace a file unasked.
TEST(GuiSavePgn, AskedBeforeAFileIsReplaced) {
    QTemporaryDir folder;
    QFile file(folder.filePath("all.pgn"));
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.close();
    QWidget window;
    EXPECT_EQ(tempo::gui::withPgnSuffix(&window, {}), QString());
    EXPECT_EQ(tempo::gui::withPgnSuffix(&window, folder.filePath("new")), folder.filePath("new.pgn"));
    EXPECT_EQ(tempo::gui::withPgnSuffix(&window, folder.filePath("games 28.12")), folder.filePath("games 28.12.pgn"));
    // The file dialog has asked about this one itself.
    EXPECT_EQ(tempo::gui::withPgnSuffix(&window, folder.filePath("all.pgn")), folder.filePath("all.pgn"));
    answerNextDialog(window, "Cancel");
    EXPECT_EQ(tempo::gui::withPgnSuffix(&window, folder.filePath("all")), QString());
    answerNextDialog(window, "Replace");
    EXPECT_EQ(tempo::gui::withPgnSuffix(&window, folder.filePath("all")), folder.filePath("all.pgn"));
}

// REQ-DB-01d: however many files make trouble, the window keeps its size.
TEST(GuiDatabase, AReportNeverMakesTheWindowWider) {
    QTemporaryDir folder;
    tempo::db::GameDatabase database(folder.filePath("games.db"));
    ASSERT_TRUE(database.open());
    tempo::gui::DatabaseDialog dialog(database);
    dialog.show();
    QTest::qWait(20);
    const int width = dialog.width();
    QStringList files;
    for (int number = 0; number < 30; ++number) {
        files.push_back(folder.filePath(QString("a_file_with_a_long_name_that_is_not_there_%1.pgn").arg(number)));
    }
    dialog.import(files);
    ASSERT_TRUE(QTest::qWaitFor([&] { return !dialog.isImporting(); }, 5000));
    QTest::qWait(20);
    EXPECT_EQ(dialog.width(), width);
    EXPECT_LE(dialog.minimumSizeHint().width(), width);
    QPushButton* details = nullptr;
    for (QPushButton* button : dialog.findChildren<QPushButton*>()) {
        details = button->text() == "What went wrong?" ? button : details;
    }
    ASSERT_NE(details, nullptr);
    EXPECT_TRUE(details->isVisible());
    answerNextDialog(dialog, "OK");
    details->click();
}

// The Mac style puts close buttons on the left. All tabs have them on the right, also those made before Tempo's style.
TEST(GuiGameTabBar, EveryTabHasItsCloseButtonOnTheRight) {
    class MacLikeStyle : public QProxyStyle {
    public:
        MacLikeStyle() : QProxyStyle("Fusion") {}
        int styleHint(StyleHint hint, const QStyleOption* option, const QWidget* widget, QStyleHintReturn* data) const override {
            return hint == SH_TabBar_CloseButtonPosition ? QTabBar::LeftSide
                                                         : QProxyStyle::styleHint(hint, option, widget, data);
        }
    };
    MacLikeStyle macLike;
    tempo::gui::GameTabBar tabs;
    tabs.setStyle(&macLike);
    tabs.addGame(7);
    tabs.setStyle(QApplication::style());
    tabs.addGame(8);
    std::vector<int> closed;
    QObject::connect(&tabs, &tempo::gui::GameTabBar::closeRequested, [&](int id) { closed.push_back(id); });
    for (int index = 0; index < 2; ++index) {
        EXPECT_EQ(tabs.tabButton(index, QTabBar::LeftSide), nullptr);
        auto* close = qobject_cast<QAbstractButton*>(tabs.tabButton(index, QTabBar::RightSide));
        ASSERT_NE(close, nullptr);
        close->click();
    }
    EXPECT_EQ(closed, (std::vector<int>{7, 8}));
}

// Captured pieces of the window's own colour get an edge, the others look as on the board.
TEST(GuiPlayerStrip, CapturedPiecesStandOutInBothThemes) {
    using tempo::core::Color;
    const QVariant before = qApp->property("tempo/effectiveTheme");
    for (const char* theme : {"dark", "light"}) {
        qApp->setProperty("tempo/effectiveTheme", theme);
        const QColor background = tempo::gui::currentStyleTokens().backgroundBase;
        for (const Color won : {Color::White, Color::Black}) {
            tempo::gui::PlayerStrip strip;
            strip.resize(200, 36);
            QPalette palette = strip.palette();
            palette.setColor(QPalette::Window, background);
            strip.setPalette(palette);
            strip.setPieceSet("maestro", QStringLiteral(TEMPO_TEST_SOURCE_DIR "/assets"));
            strip.setPlayer("", tempo::core::oppositeColor(won));
            strip.setMaterial({{{tempo::core::PieceType::Rook, won}}, 0});
            const QImage image = strip.grab().toImage();
            int clearPixels = 0;
            for (int y = 0; y < image.height(); ++y) {
                for (int x = 30; x < image.width(); ++x) {
                    clearPixels += std::abs(image.pixelColor(x, y).lightness() - background.lightness()) > 100;
                }
            }
            EXPECT_GT(clearPixels, 60) << theme << " window, " << (won == Color::White ? "white" : "black") << " rook";
        }
    }
    qApp->setProperty("tempo/effectiveTheme", before);
}

// REQ-GUI-03a, REQ-GUI-03f: several games go on at once, each in its own tab.
TEST(GuiMainWindow, EveryGameHasItsOwnTab) {
#ifdef Q_OS_LINUX
    auto quick = thinkingEngine();
    quick.name = "Quick";
    quick.arguments = {"uci", "deterministic"};
    ASSERT_TRUE(tempo::engine::EngineRegistry::save(
        {quick, thinkingEngine()},
        tempo::gui::engineRegistryPath(*tempo::engine::openSettings()).toStdString(), nullptr));
    tempo::gui::MainWindow window;
    window.resize(1200, 780);
    window.show();
    auto* board = window.findChild<tempo::gui::BoardStage*>()->board();
    auto* moves = window.findChild<tempo::gui::MoveText*>();
    auto* tabs = window.findChild<tempo::gui::GameTabBar*>();
    ASSERT_NE(tabs, nullptr);
    const auto trigger = [&](const QString& text) {
        for (QAction* action : window.findChildren<QAction*>()) {
            if (action->text().remove("...") == text) {
                action->trigger();
                return;
            }
        }
        ADD_FAILURE() << "No action " << text.toStdString();
    };
    // Presses a button of the dialog that opens next.
    bool asked = false;
    const auto answer = [&](const QString& button) {
        asked = false;
        QTimer::singleShot(0, &window, [&asked, button] {
            for (QPushButton* candidate : QApplication::activeModalWidget()->findChildren<QPushButton*>()) {
                if (candidate->text().remove('&') == button) {
                    asked = true;
                    candidate->click();
                    return;
                }
            }
        });
    };
    const auto play = [&](const char* san) {
        const auto move = tempo::core::moveFromSan(san, tempo::core::standardRules().initialBoard());
        ASSERT_TRUE(move.hasValue());
        emit board->moveRequested(move.value(), false);
    };

    const auto flipped = [&] {
        return board->squareRect(Square::A1).center().y() < board->squareRect(Square::A8).center().y();
    };

    // The first game takes the empty board, so there is nothing to choose from yet.
    EXPECT_EQ(tabs->count(), 1);
    EXPECT_FALSE(tabs->isVisible());
    answer("Start Game");
    trigger("New Game");
    ASSERT_TRUE(asked);
    EXPECT_EQ(tabs->count(), 1);
    EXPECT_EQ(tabs->tabText(0), "vs Quick");
    ASSERT_TRUE(QTest::qWaitFor([&] { return tabs->tabToolTip(0).endsWith("your turn"); }, 5000));

    // The engine answers in the first game while the second one is on the board.
    play("e4");
    EXPECT_FALSE(tabs->tabToolTip(0).endsWith("your turn"));
    answer("Start Game");
    trigger("New Game");
    ASSERT_EQ(tabs->count(), 2);
    EXPECT_TRUE(tabs->isVisible());
    EXPECT_EQ(tabs->currentIndex(), 1);
    EXPECT_EQ(tabs->tabText(1), "vs Quick (2)");
    EXPECT_EQ(moves->plainText(), "");
    ASSERT_TRUE(QTest::qWaitFor([&] { return tabs->tabToolTip(0).endsWith("your turn"); }, 5000));
    EXPECT_EQ(moves->plainText(), "");
    EXPECT_FALSE(tabs->tabIcon(0).isNull());

    tabs->setCurrentIndex(0);
    EXPECT_TRUE(moves->plainText().startsWith("1. e4 ")) << moves->plainText().toStdString();
    trigger("Next Tab");
    EXPECT_EQ(tabs->currentIndex(), 1);
    EXPECT_EQ(moves->plainText(), "");

    // A free board is a tab as well, and what was turned there stays turned only there.
    trigger("New Free Board");
    ASSERT_EQ(tabs->count(), 3);
    EXPECT_EQ(tabs->tabText(2), "Free board");
    trigger("Flip Board");
    EXPECT_TRUE(flipped());
    trigger("Previous Tab");
    EXPECT_FALSE(flipped());
    trigger("Next Tab");
    EXPECT_TRUE(flipped());
    trigger("Flip Board");
    trigger("Close Tab");
    ASSERT_EQ(tabs->count(), 2);
    EXPECT_EQ(tabs->currentIndex(), 1);

    // A game that runs is closed only after a question.
    answer("Cancel");
    trigger("Close Tab");
    EXPECT_TRUE(asked);
    ASSERT_EQ(tabs->count(), 2);
    answer("Close Game");
    trigger("Close Tab");
    EXPECT_TRUE(asked);
    ASSERT_EQ(tabs->count(), 1);
    EXPECT_TRUE(moves->plainText().startsWith("1. e4 "));
    answer("Cancel");
    EXPECT_FALSE(window.close());
    EXPECT_TRUE(asked);

    // The window keeps a board.
    answer("Close Game");
    trigger("Close Tab");
    ASSERT_EQ(tabs->count(), 1);
    EXPECT_EQ(tabs->tabText(0), "Free board");
    EXPECT_EQ(moves->plainText(), "");
    EXPECT_TRUE(window.close());
    QFile::remove(tempo::gui::engineRegistryPath(*tempo::engine::openSettings()));
#else
    GTEST_SKIP() << "The window would read the settings of the person who runs the tests.";
#endif
}

// Settings of older versions stay, although they are stored under another name now.
TEST(GuiSettings, OldSettingsAreCopiedOnce) {
#ifdef Q_OS_LINUX
    const QByteArray before = qgetenv("XDG_CONFIG_HOME");
    QTemporaryDir home;
    QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, home.path());
    {
        QSettings old("OpenAI", "Tempo");
        old.setValue("preferences/pieceSet", "alpha");
        old.sync();
        QFile list(home.filePath("OpenAI/engines.json"));
        ASSERT_TRUE(list.open(QIODevice::WriteOnly));
        list.write("[]");
    }
    EXPECT_EQ(tempo::engine::openSettings()->value("preferences/pieceSet").toString(), "alpha");
    EXPECT_TRUE(QFile::exists(home.filePath("Tempo/engines.json")));

    tempo::engine::openSettings()->setValue("preferences/pieceSet", "merida");
    EXPECT_EQ(tempo::engine::openSettings()->value("preferences/pieceSet").toString(), "merida");
    QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, QString::fromUtf8(before));
#endif
}

TEST(GuiEngineArguments, SpacesAndQuotesSurviveTheTextField) {
    const std::vector<std::string> arguments = {"--book", "My Books/a b.bin", "say \"hi\"", "a=b"};
    EXPECT_EQ(tempo::gui::argumentsFromText(tempo::gui::argumentsToText(arguments)), arguments);
    EXPECT_EQ(tempo::gui::argumentsToText({"uci", "fast"}), "uci fast");
    EXPECT_EQ(
        tempo::gui::argumentsFromText("  --log  \"/tmp/my log\" "), (std::vector<std::string>{"--log", "/tmp/my log"}));
}

// REQ-ASSET-01e: a check was silent, because the standard set had an empty file for it.
TEST(GuiSound, EveryCueCanBeHeard) {
    using tempo::gui::SoundCue;
    const auto contents = [](const QString& path) {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const QString root = QStringLiteral(TEMPO_TEST_SOURCE_DIR "/assets");
    for (const QString set : {"standard", "piano", "robot", "instrument"}) {
        tempo::gui::SoundPlayer player;
        player.setAssetRoot(root);
        player.setSoundSet(set);
        for (const SoundCue cue : {SoundCue::GameStart, SoundCue::Move, SoundCue::Capture, SoundCue::Check,
                 SoundCue::LowTime, SoundCue::GameEnd, SoundCue::GameDraw, SoundCue::Error}) {
            const QString path = player.clipFor(cue);
            ASSERT_FALSE(path.isEmpty()) << set.toStdString() << " " << static_cast<int>(cue);
            for (const char* type : {".mp3", ".ogg"}) {
                const QString clip = path.chopped(4) + type;
                EXPECT_NE(contents(clip), contents(root + "/sound/Silence" + type)) << clip.toStdString();
            }
        }
    }
}

TEST(GuiSound, ACheckIsHeardBeforeACapture) {
    auto position = tempo::core::standardRules().initialBoard();
    std::vector<tempo::gui::SoundCue> cues;
    for (const char* san : {"e4", "e5", "Qh5", "Nc6", "Qxf7+"}) {
        const auto move = tempo::core::moveFromSan(san, position);
        ASSERT_TRUE(move.hasValue());
        position.makeMove(move.value());
        cues.push_back(tempo::gui::moveCue(move.value(), position));
    }
    EXPECT_EQ(cues.front(), tempo::gui::SoundCue::Move);
    EXPECT_EQ(cues.back(), tempo::gui::SoundCue::Check);
}

TEST(GuiSound, UsesAPlayerThatIsInstalled) {
#if defined(Q_OS_LINUX)
    const QByteArray oldPath = qgetenv("PATH");
    QTemporaryDir programs;
    qputenv("PATH", programs.path().toUtf8());
    EXPECT_FALSE(tempo::gui::SoundPlayer::canPlay());
    QFile player(programs.filePath("paplay"));
    ASSERT_TRUE(player.open(QIODevice::WriteOnly));
    player.close();
    player.setPermissions(QFile::ReadOwner | QFile::ExeOwner);
    const auto command = tempo::gui::SoundPlayer::playCommand("/a/Move.ogg", 50);
    qputenv("PATH", oldPath);
    ASSERT_TRUE(command.has_value());
    EXPECT_EQ(command->program, player.fileName());
    EXPECT_EQ(command->arguments, QStringList({"--volume", "32768", "/a/Move.ogg"}));
#endif
}

}  // namespace

int main(int argc, char** argv) {
    // Settings of the person who runs the tests stay untouched.
    QTemporaryDir home;
    qputenv("XDG_CONFIG_HOME", home.path().toUtf8());
    qputenv("XDG_DATA_HOME", home.path().toUtf8());
    // No window has to appear on the screen, and machines without one can run the tests.
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
