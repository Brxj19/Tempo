#include <atomic>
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
    // macOS checks a new program on its first start, which can take most of a second
    definition.timeoutPolicy.handshakeMs = 5000;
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

TimeControl fiveMinutes() {
    TimeControl timeControl;
    timeControl.periods = {{0, 300000, false}};
    return timeControl;
}

tempo::core::Move moveFrom(const Game& game, const std::string& san) {
    const auto move = tempo::core::moveFromSan(san, game.snapshot().board);
    EXPECT_TRUE(move.hasValue()) << san;
    return move.value();
}

PlayerSpec makeThinker(const std::string& name) {
    PlayerSpec player = makeEnginePlayer(name, "thinks_until_stop");
    player.engineDefinition->timeoutPolicy.searchMs = 20000;
    return player;
}

// The game must not wait for an engine that thinks (REQ-MATCH-01).
TEST(GameTest, StopEndsASearchThatWouldNeverEnd) {
    std::atomic<bool> stop{false};
    Game game;
    game.setInterruption([&] { return stop.load() ? Interruption::Stop : Interruption::None; });
    std::thread runner([&] { game.start(makeThinker("A"), makeThinker("B"), fiveMinutes(), StartPosition::standard()); });
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    const auto asked = std::chrono::steady_clock::now();
    stop = true;
    runner.join();
    EXPECT_LT(std::chrono::steady_clock::now() - asked, std::chrono::seconds(2));
    EXPECT_FALSE(game.isRunning());
    EXPECT_EQ(game.result().termination, GameTermination::Stopped);
    EXPECT_TRUE(game.moveRecords().empty());
}

TEST(GameTest, APersonCanResignWhileTheEngineThinks) {
    std::atomic<bool> resign{false};
    Game game;
    game.setInterruption([&] { return resign.load() ? Interruption::WhiteResigns : Interruption::None; });
    game.start(makeHumanPlayer("Me"), makeThinker("Engine"), fiveMinutes(), StartPosition::standard());
    game.submitHumanMove(moveFrom(game, "e4"));
    std::thread runner([&] { game.processEngineTurn(); });
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    resign = true;
    runner.join();
    EXPECT_EQ(game.result().outcome, GameOutcome::BlackWin);
    EXPECT_EQ(game.result().termination, GameTermination::Resignation);
    // The time that the engine thought stays on its clock.
    EXPECT_LE(*game.snapshot().blackClock.remainingMs, 299750);
}

TEST(GameTest, LiveClockRunsOnlyForTheSideToMoveAndKeepsItsTimeAtTheEnd) {
    Game game;
    game.start(makeHumanPlayer("A"), makeHumanPlayer("B"), fiveMinutes(), StartPosition::standard());
    const GameSnapshot snapshot = game.snapshot();
    const auto later = snapshot.takenAt + std::chrono::milliseconds(4000);
    ASSERT_EQ(snapshot.clockRunningFor, tempo::core::Color::White);
    EXPECT_EQ(*liveClock(snapshot, tempo::core::Color::White, later).remainingMs, *snapshot.whiteClock.remainingMs - 4000);
    EXPECT_EQ(*liveClock(snapshot, tempo::core::Color::Black, later).remainingMs, 300000);

    std::this_thread::sleep_for(std::chrono::milliseconds(120));
    game.resign(tempo::core::Color::White);
    const GameSnapshot ended = game.snapshot();
    EXPECT_LE(*ended.whiteClock.remainingMs, 299880);
    EXPECT_FALSE(ended.clockRunningFor.has_value());
}

TEST(GameTest, TakeBackReturnsMovesAndTime) {
    Game game;
    game.start(makeHumanPlayer("Me"), makeEnginePlayer("Engine", "interactive"), fiveMinutes(), StartPosition::standard());
    EXPECT_FALSE(game.takeBack());
    std::this_thread::sleep_for(std::chrono::milliseconds(60));
    game.submitHumanMove(moveFrom(game, "e4"));
    EXPECT_FALSE(game.takeBack()) << "the engine is to move";
    game.processEngineTurn();
    ASSERT_EQ(game.moveRecords().size(), 2U);
    EXPECT_LE(*game.snapshot().whiteClock.remainingMs, 299940);

    ASSERT_TRUE(game.takeBack());
    EXPECT_TRUE(game.moveRecords().empty());
    EXPECT_EQ(game.snapshot().board.toFen(), StartPosition::standard().board.toFen());
    EXPECT_GT(*game.snapshot().whiteClock.remainingMs, 299940);

    game.submitHumanMove(moveFrom(game, "d4"));
    game.processEngineTurn();
    EXPECT_EQ(game.moveRecords().size(), 2U);
    EXPECT_EQ(game.result().outcome, GameOutcome::Ongoing);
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

TEST(OpeningsTest, PgnFilesGiveOneOpeningPerGameWhateverTheResult) {
    const std::string pgn =
        "[Event \"A\"]\n[Opening \"Italian\"]\n\n1.e4 e5 2.Nf3 Nc6 3.Bc4 (3. Bb5 a6) Bc5 1/2-1/2\n\n"
        "[Event \"B\"]\n\n1. d4 d5 *\n\n"
        "[Event \"C\"]\n\n1. c4 e5 0-1\n";
    const auto suite = loadOpenings(pgn, OpeningFormat::Pgn, 4);
    ASSERT_TRUE(suite.hasValue()) << suite.error();
    ASSERT_EQ(suite.value().size(), 3U);
    EXPECT_EQ(suite.value().positions()[0].source, "Italian");
    EXPECT_EQ(suite.value().positions()[0].history.size(), 4U);
    EXPECT_EQ(suite.value().positions()[1].history.size(), 2U);
    EXPECT_EQ(suite.value().positions()[2].source, "C");
}

TEST(OpeningsTest, EpdOperationsAreRead) {
    const std::string epd =
        "# a comment\n"
        "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - bm c5; id \"King; pawn\";\n"
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - hmvc 3; fmvn 9;\n"
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 2 7\n";
    const auto suite = loadOpenings(epd, OpeningFormat::Epd, 0);
    ASSERT_TRUE(suite.hasValue()) << suite.error();
    ASSERT_EQ(suite.value().size(), 3U);
    EXPECT_EQ(suite.value().positions()[0].source, "King; pawn");
    EXPECT_EQ(suite.value().positions()[1].board.halfmoveClock(), 3);
    EXPECT_EQ(suite.value().positions()[1].board.fullmoveNumber(), 9);
    EXPECT_EQ(suite.value().positions()[2].board.fullmoveNumber(), 7);
}

TEST(OpeningsTest, ErrorsNameTheOpening) {
    const auto epd = loadOpenings("\nnot a position at all\n", OpeningFormat::Epd, 0);
    ASSERT_FALSE(epd.hasValue());
    EXPECT_NE(epd.error().find("line 2"), std::string::npos) << epd.error();
    const auto pgn = loadOpenings("1. e4 e5 *\n1. e4 Ke3 *\n", OpeningFormat::Pgn, 0);
    ASSERT_FALSE(pgn.hasValue());
    EXPECT_NE(pgn.error().find("game 2"), std::string::npos) << pgn.error();
    // Nobody can move after the fool's mate
    EXPECT_FALSE(loadOpenings("1. f3 e5 2. g4 Qh4# 0-1", OpeningFormat::Pgn, 0).hasValue());

    EXPECT_EQ(openingFormatForPath("/tmp/Book.PGN"), OpeningFormat::Pgn);
    EXPECT_EQ(openingFormatForPath("a.epd"), OpeningFormat::Epd);
    EXPECT_EQ(openingFormatForPath(""), OpeningFormat::Epd);
}

TEST(GameTest, XboardEnginesPlayAWholeGameAndMayResign) {
    const auto player = [](const std::string& name, const std::string& mode) {
        PlayerSpec spec = makeEnginePlayer(name, mode);
        spec.engineDefinition->protocol = tempo::engine::EngineProtocol::Cecp;
        spec.engineDefinition->arguments = {"cecp", mode};
        return spec;
    };
    TimeControl control;
    control.periods = {{0, 60000, false}};
    AdjudicationConfig adjudication;
    adjudication.maxMoves = 30;
    Game game(adjudication);
    game.start(player("White", "plays"), player("Black", "old"), control, StartPosition::standard());
    EXPECT_EQ(game.result().termination, GameTermination::Repetition) << game.result().reason;

    Game given(adjudication);
    given.start(player("White", "plays"), player("Black", "resigns"), control, StartPosition::standard());
    EXPECT_EQ(given.result().outcome, GameOutcome::WhiteWin);
    EXPECT_EQ(given.result().termination, GameTermination::Resignation);
}

}  // namespace
}  // namespace tempo::match
