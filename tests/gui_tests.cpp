#include <optional>

#include <QApplication>
#include <QComboBox>
#include <QDockWidget>
#include <QImage>
#include <QLineEdit>
#include <QTemporaryDir>
#include <QtTest/QTest>

#include <gtest/gtest.h>

#include "core/variant.hpp"
#include "gui/board/board_stage.hpp"
#include "gui/board/board_widget.hpp"
#include "gui/board/eval_bar.hpp"
#include "gui/board/player_strip.hpp"
#include "gui/clock_text.hpp"
#include "gui/dialogs/new_game_dialog.hpp"
#include "gui/engine_support.hpp"
#include "gui/icons.hpp"
#include "gui/mainwindow.hpp"
#include "gui/panels/engine_output_panel.hpp"
#include "gui/panels/tournament_panel.hpp"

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
