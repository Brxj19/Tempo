#include <optional>
#include <string>
#include <thread>
#include <chrono>

#include <gtest/gtest.h>

#include "match/game.hpp"
#include "match/openings.hpp"
#include "pgn/pgn.hpp"

namespace tempo::match {
namespace {

std::string mockEnginePath() {
    return std::string(TEMPO_TEST_BINARY_DIR) + "/tempo_mock_engine";
}

tempo::engine::EngineDefinition makeDefinition(const std::string& name, const std::string& mode) {
    tempo::engine::EngineDefinition definition;
    definition.name = name;
    definition.executablePath = mockEnginePath();
    definition.protocol = tempo::engine::EngineProtocol::Uci;
    definition.arguments = {"uci", mode};
    definition.timeoutPolicy.handshakeMs = 500;
    definition.timeoutPolicy.readyMs = 500;
    definition.timeoutPolicy.searchMs = 500;
    definition.timeoutPolicy.quitMs = 500;
    definition.timeoutPolicy.ioPollMs = 20;
    return definition;
}

PlayerSpec makeEnginePlayer(const std::string& name, const std::string& mode) {
    PlayerSpec player;
    player.kind = PlayerKind::Engine;
    player.name = name;
    player.engineDefinition = makeDefinition(name, mode);
    return player;
}

PlayerSpec makeHumanPlayer(const std::string& name) {
    PlayerSpec player;
    player.kind = PlayerKind::Human;
    player.name = name;
    return player;
}

TimeControl fixedNodesTimeControl() {
    TimeControl timeControl;
    timeControl.fixedNodes = 1024;
    return timeControl;
}

TEST(GameTest, DeterministicMockGameCompletesByMaxMoves) {
    AdjudicationConfig adjudication;
    adjudication.maxMoves = 4;
    Game game(adjudication);
    std::optional<GameError> error;
    game.errorOccurred.connect([&](const GameError& gameError) { error = gameError; });

    game.start(
        makeEnginePlayer("Mock White", "deterministic"),
        makeEnginePlayer("Mock Black", "deterministic"),
        fixedNodesTimeControl(),
        StartPosition::standard());

    ASSERT_FALSE(error.has_value()) << (error.has_value() ? error->message : "");
    EXPECT_EQ(game.result().outcome, GameOutcome::Draw);
    EXPECT_EQ(game.result().termination, GameTermination::MaxMovesDraw);
    EXPECT_FALSE(game.moveRecords().empty());
    EXPECT_FALSE(game.isRunning());
}

TEST(GameTest, IllegalEngineMoveLosesTheGameAndReportsTypedError) {
    AdjudicationConfig adjudication;
    Game game(adjudication);
    std::optional<GameError> error;
    game.errorOccurred.connect([&](const GameError& gameError) { error = gameError; });

    game.start(
        makeEnginePlayer("Mock White", "illegal_move"),
        makeEnginePlayer("Mock Black", "deterministic"),
        fixedNodesTimeControl(),
        StartPosition::standard());

    ASSERT_TRUE(error.has_value()) << game.result().reason;
    EXPECT_EQ(error->code, GameErrorCode::IllegalMove);
    EXPECT_EQ(error->side, tempo::core::Color::White);
    EXPECT_EQ(game.result().outcome, GameOutcome::BlackWin);
    EXPECT_EQ(game.result().termination, GameTermination::IllegalMove);
    EXPECT_FALSE(game.isRunning());
}

TEST(GameTest, SeededOpeningSelectionAndFixedNodesProduceDeterministicPgn) {
    const std::string epd = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1\n";
    auto suite = loadOpenings(epd, OpeningFormat::Epd, 0);
    ASSERT_TRUE(suite.hasValue()) << suite.error();

    auto openingOne = selectOpening(suite.value(), 0, OpeningOrder::SeededRandom, false, 42);
    auto openingTwo = selectOpening(suite.value(), 0, OpeningOrder::SeededRandom, false, 42);
    ASSERT_TRUE(openingOne.hasValue()) << openingOne.error();
    ASSERT_TRUE(openingTwo.hasValue()) << openingTwo.error();

    StartPosition startOne;
    startOne.board = openingOne.value().position.board;
    startOne.history = openingOne.value().position.history;
    startOne.openingSource = openingOne.value().position.source;

    StartPosition startTwo = startOne;

    AdjudicationConfig adjudication;
    adjudication.maxMoves = 4;
    Game first(adjudication);
    Game second(adjudication);

    first.start(
        makeEnginePlayer("Mock White", "deterministic"),
        makeEnginePlayer("Mock Black", "deterministic"),
        fixedNodesTimeControl(),
        startOne);
    second.start(
        makeEnginePlayer("Mock White", "deterministic"),
        makeEnginePlayer("Mock Black", "deterministic"),
        fixedNodesTimeControl(),
        startTwo);

    tempo::pgn::WriteOptions options;
    options.includeAnnotations = true;
    options.includeTimeAnnotations = false;
    options.dateOverride = "2026.06.16";

    EXPECT_EQ(tempo::pgn::write(first, options), tempo::pgn::write(second, options));
}

TEST(GameTest, HotseatGameAcceptsLegalHumanMovesAndRejectsIllegalOnes) {
    Game game;
    std::optional<GameError> error;
    game.errorOccurred.connect([&](const GameError& gameError) { error = gameError; });

    TimeControl timeControl;
    timeControl.periods = {{0, 60000, false}};
    game.start(
        makeHumanPlayer("White"),
        makeHumanPlayer("Black"),
        timeControl,
        StartPosition::standard());

    EXPECT_TRUE(game.isRunning());
    EXPECT_EQ(game.sideToMove(), tempo::core::Color::White);

    game.submitHumanMove(tempo::core::Move{
        tempo::core::Square::E2,
        tempo::core::Square::E5,
        tempo::core::PieceType::None,
        tempo::core::MoveType::Quiet});
    ASSERT_TRUE(error.has_value());
    EXPECT_EQ(error->code, GameErrorCode::IllegalMove);
    EXPECT_TRUE(game.moveRecords().empty());

    error.reset();
    auto legal = tempo::core::moveFromUci("e2e4", game.snapshot().board);
    ASSERT_TRUE(legal.hasValue());
    game.submitHumanMove(legal.value());

    EXPECT_FALSE(error.has_value());
    ASSERT_EQ(game.moveRecords().size(), 1U);
    EXPECT_EQ(game.moveRecords().front().san, "e4");
    EXPECT_EQ(game.sideToMove(), tempo::core::Color::Black);
}

TEST(GameTest, HotseatSnapshotShowsLiveClockCountdown) {
    Game game;
    TimeControl timeControl;
    timeControl.fixedMoveTimeMs = 200;
    game.start(
        makeHumanPlayer("White"),
        makeHumanPlayer("Black"),
        timeControl,
        StartPosition::standard());

    const auto before = game.snapshot().whiteClock.remainingMs.value_or(0);
    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    const auto after = game.snapshot().whiteClock.remainingMs.value_or(0);
    EXPECT_LT(after, before);
}

TEST(GameTest, HumanVsEngineTurnHandoffUsesValidatedGameFlow) {
    Game game;
    std::optional<GameError> error;
    game.errorOccurred.connect([&](const GameError& gameError) { error = gameError; });

    TimeControl timeControl;
    timeControl.fixedNodes = 512;
    game.start(
        makeHumanPlayer("White"),
        makeEnginePlayer("Mock Black", "deterministic"),
        timeControl,
        StartPosition::standard());

    EXPECT_TRUE(game.isRunning());
    EXPECT_TRUE(game.isHumanTurn());
    EXPECT_FALSE(game.isEngineTurn());

    auto legal = tempo::core::moveFromUci("e2e4", game.snapshot().board);
    ASSERT_TRUE(legal.hasValue());
    game.submitHumanMove(legal.value());

    EXPECT_FALSE(error.has_value());
    EXPECT_TRUE(game.isEngineTurn());
    game.processEngineTurn();

    EXPECT_FALSE(error.has_value());
    ASSERT_EQ(game.moveRecords().size(), 2U);
    EXPECT_EQ(game.moveRecords().front().san, "e4");
    EXPECT_EQ(game.moveRecords().back().side, tempo::core::Color::Black);
    EXPECT_TRUE(game.isHumanTurn());
}

}  // namespace
}  // namespace tempo::match
