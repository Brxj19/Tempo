#include <optional>
#include <string>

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
    definition.timeoutPolicy.handshakeMs = 200;
    definition.timeoutPolicy.readyMs = 200;
    definition.timeoutPolicy.searchMs = 200;
    definition.timeoutPolicy.quitMs = 200;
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

}  // namespace
}  // namespace tempo::match
