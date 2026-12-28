#include <optional>

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDockWidget>
#include <QImage>
#include <QFile>
#include <QLineEdit>
#include <QSettings>
#include <QTableWidget>
#include <QThread>
#include <QTemporaryDir>
#include <QtTest/QTest>

#include <gtest/gtest.h>

#include "core/notation.hpp"
#include "core/variant.hpp"
#include "engine/settings_store.hpp"
#include "gui/analysis_worker.hpp"
#include "gui/game_worker.hpp"
#include "gui/board/board_stage.hpp"
#include "gui/board/board_widget.hpp"
#include "gui/board/eval_bar.hpp"
#include "gui/board/piece_motion.hpp"
#include "gui/board/player_strip.hpp"
#include "gui/clock_text.hpp"
#include "gui/dialogs/new_game_dialog.hpp"
#include "gui/engine_support.hpp"
#include "gui/icons.hpp"
#include "gui/mainwindow.hpp"
#include "gui/panels/engine_output_panel.hpp"
#include "gui/panels/tournament_panel.hpp"
#include "gui/sound_player.hpp"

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
    // No wide empty margins beside the board, once the window has settled.
    const auto margin = [&] { return stage->width() - stage->board()->boardRect().width(); };
    EXPECT_TRUE(QTest::qWaitFor([&] { return margin() < 80; }, 2000)) << margin();
    // Also after the window changed its size.
    window.resize(960, 700);
    const auto boardWidth = [&] { return stage->board()->boardRect().width(); };
    EXPECT_TRUE(QTest::qWaitFor([&] { return boardWidth() > 440; }, 2000)) << boardWidth();
    EXPECT_LT(margin(), 80);

    // A width that the user chose stays.
    QTest::qWait(20);
    window.resizeDocks({moves}, {330}, Qt::Horizontal);
    QTest::qWait(20);
    window.resize(1400, 700);
    QTest::qWait(50);
    EXPECT_EQ(moves->width(), 330);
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

// REQ-GUI-02a, REQ-GUI-02b
TEST(GuiMainWindow, MovesOfTheFreeBoardCanBeTakenBack) {
#ifdef Q_OS_LINUX
    tempo::gui::MainWindow window;
    auto* board = window.findChild<tempo::gui::BoardStage*>()->board();
    auto* moves = window.findChild<QDockWidget*>("move_list_dock")->findChild<QTableWidget*>();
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
    ASSERT_EQ(moves->rowCount(), 2);
    EXPECT_EQ(moves->item(1, 0)->text(), "Nf3");

    takeBack->trigger();
    EXPECT_EQ(moves->rowCount(), 1);
    EXPECT_EQ(moves->item(0, 1)->text(), "e5");
    takeBack->trigger();
    ASSERT_EQ(moves->rowCount(), 1);
    EXPECT_EQ(moves->item(0, 1), nullptr);
    takeBack->trigger();
    EXPECT_EQ(moves->rowCount(), 0);
    EXPECT_FALSE(takeBack->isEnabled());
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
