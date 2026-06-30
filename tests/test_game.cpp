#include <optional>
#include <string>
#include <thread>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>

#include <gtest/gtest.h>

#include "match/game.hpp"
#include "match/book.hpp"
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

void writeUint16Be(std::ofstream& stream, std::uint16_t value) {
    const unsigned char bytes[2] = {
        static_cast<unsigned char>((value >> 8U) & 0xffU),
        static_cast<unsigned char>(value & 0xffU)};
    stream.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
}

void writeUint32Be(std::ofstream& stream, std::uint32_t value) {
    const unsigned char bytes[4] = {
        static_cast<unsigned char>((value >> 24U) & 0xffU),
        static_cast<unsigned char>((value >> 16U) & 0xffU),
        static_cast<unsigned char>((value >> 8U) & 0xffU),
        static_cast<unsigned char>(value & 0xffU)};
    stream.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
}

void writeUint64Be(std::ofstream& stream, std::uint64_t value) {
    const unsigned char bytes[8] = {
        static_cast<unsigned char>((value >> 56U) & 0xffU),
        static_cast<unsigned char>((value >> 48U) & 0xffU),
        static_cast<unsigned char>((value >> 40U) & 0xffU),
        static_cast<unsigned char>((value >> 32U) & 0xffU),
        static_cast<unsigned char>((value >> 24U) & 0xffU),
        static_cast<unsigned char>((value >> 16U) & 0xffU),
        static_cast<unsigned char>((value >> 8U) & 0xffU),
        static_cast<unsigned char>(value & 0xffU)};
    stream.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
}

std::filesystem::path createSingleMoveBook(const tempo::core::Board& board) {
    const auto path = std::filesystem::temp_directory_path() / "tempo_game_book.bin";
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    const std::uint16_t rawMove = static_cast<std::uint16_t>(
        tempo::core::squareIndex(tempo::core::Square::E4) |
        (tempo::core::squareIndex(tempo::core::Square::E2) << 6));
    writeUint64Be(stream, PolyglotBook::hash(board));
    writeUint16Be(stream, rawMove);
    writeUint16Be(stream, 100);
    writeUint32Be(stream, 0);
    return path;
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

TEST(GameTest, ExternalStockfishCanReplyToHumanMoveWhenConfigured) {
    const char* stockfishPath = std::getenv("TEMPO_STOCKFISH_PATH");
    if (stockfishPath == nullptr || std::string(stockfishPath).empty()) {
        GTEST_SKIP() << "Set TEMPO_STOCKFISH_PATH to run the external Stockfish integration check";
    }

    tempo::engine::EngineDefinition stockfish;
    stockfish.name = "Stockfish";
    stockfish.executablePath = stockfishPath;
    stockfish.protocol = tempo::engine::EngineProtocol::Uci;

    Game game;
    std::optional<GameError> error;
    game.errorOccurred.connect([&](const GameError& gameError) { error = gameError; });

    TimeControl timeControl;
    timeControl.periods = {{0, 60000, false}};
    game.start(
        makeHumanPlayer("White"),
        PlayerSpec{PlayerKind::Engine, "Stockfish", stockfish},
        timeControl,
        StartPosition::standard());

    ASSERT_TRUE(game.isRunning());
    auto legal = tempo::core::moveFromUci("e2e4", game.snapshot().board);
    ASSERT_TRUE(legal.hasValue());
    game.submitHumanMove(legal.value());

    ASSERT_FALSE(error.has_value()) << error->message;
    ASSERT_TRUE(game.isEngineTurn());
    game.processEngineTurn();

    ASSERT_FALSE(error.has_value()) << error->message;
    ASSERT_EQ(game.moveRecords().size(), 2U);
    EXPECT_EQ(game.moveRecords().front().san, "e4");
    EXPECT_EQ(game.moveRecords().back().side, tempo::core::Color::Black);
    EXPECT_TRUE(game.isHumanTurn());
}

TEST(GameTest, EngineCanPlayConfiguredPolyglotBookMoveBeforeSearch) {
    Game game;
    std::optional<GameError> error;
    game.errorOccurred.connect([&](const GameError& gameError) { error = gameError; });

    PlayerSpec white = makeEnginePlayer("Mock White", "deterministic");
    white.bookConfig = BookConfig{
        createSingleMoveBook(StartPosition::standard().board).string(),
        BookSelectionMode::BestWeight,
        0,
        8};

    game.start(
        white,
        makeHumanPlayer("Black"),
        fixedNodesTimeControl(),
        StartPosition::standard());

    ASSERT_FALSE(error.has_value()) << (error.has_value() ? error->message : "");
    game.processEngineTurn();

    ASSERT_FALSE(error.has_value()) << (error.has_value() ? error->message : "");
    ASSERT_EQ(game.moveRecords().size(), 1U);
    EXPECT_EQ(game.moveRecords().front().san, "e4");
    EXPECT_EQ(game.sideToMove(), tempo::core::Color::Black);
}

}  // namespace
}  // namespace tempo::match
