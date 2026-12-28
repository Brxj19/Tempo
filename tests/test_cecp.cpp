#include <chrono>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "core/board.hpp"
#include "core/notation.hpp"
#include "core/variant.hpp"
#include "engine/cecp.hpp"

namespace tempo::engine {
namespace {

std::string mockEnginePath() {
    return std::string(TEMPO_TEST_BINARY_DIR) + "/tempo_mock_engine";
}

EngineDefinition makeDefinition(const std::string& mode = "normal") {
    EngineDefinition definition;
    definition.name = "mock-cecp";
    definition.executablePath = mockEnginePath();
    definition.protocol = EngineProtocol::Cecp;
    definition.arguments = {"cecp", mode};
    // macOS checks a new program on its first start, which can take most of a second
    definition.timeoutPolicy.handshakeMs = 5000;
    definition.timeoutPolicy.searchMs = 500;
    definition.timeoutPolicy.quitMs = 500;
    definition.timeoutPolicy.ioPollMs = 20;
    return definition;
}

tempo::core::Board startBoard() {
    return tempo::core::standardRules().initialBoard();
}

}  // namespace

TEST(CecpParserTest, ParsesFeatureThinkingAndResultLines) {
    const auto features = parseCecpLine("feature myname=\"Tempo Mock CECP\" setboard=1 usermove=1 done=1");
    ASSERT_EQ(features.kind, CecpParseResult::Kind::Feature);
    EXPECT_EQ(features.features.at("done"), "1");

    const auto info = parseCecpLine("5 23 10 1000 e2e4 e7e5");
    ASSERT_EQ(info.kind, CecpParseResult::Kind::Info);
    EXPECT_EQ(info.info.depth.value_or(0), 5);
    ASSERT_TRUE(info.info.score.has_value());
    EXPECT_EQ(info.info.score->value, 23);

    const auto result = parseCecpLine("1-0 {White mates}");
    EXPECT_EQ(result.kind, CecpParseResult::Kind::Result);
    EXPECT_EQ(result.resultToken, "1-0");
}

TEST(CecpParserTest, MalformedCriticalLinesBecomeParseErrors) {
    const auto malformedFeature = parseCecpLine("feature myname=\"Broken done=1");
    EXPECT_EQ(malformedFeature.kind, CecpParseResult::Kind::ParseError);

    const auto board = startBoard();
    const auto malformedMove = parseCecpLine("move ???", board);
    EXPECT_EQ(malformedMove.kind, CecpParseResult::Kind::ParseError);
}

TEST(CecpEngineIntegrationTest, HandshakeAndSearchWorkAgainstMockEngine) {
    CecpEngine engine(makeDefinition());
    std::vector<SearchInfo> infos;
    std::optional<BestMove> bestMove;
    std::optional<EngineError> error;

    engine.infoReceived.connect([&](const SearchInfo& info) { infos.push_back(info); });
    engine.bestMoveReceived.connect([&](const BestMove& move) { bestMove = move; });
    engine.errorOccurred.connect([&](const EngineError& engineError) { error = engineError; });

    engine.start();
    ASSERT_FALSE(error.has_value()) << (error.has_value() ? error->message : "");
    EXPECT_TRUE(engine.isRunning());
    EXPECT_EQ(engine.definition().detectedName, "Tempo Mock CECP");

    engine.newGame();
    engine.setPosition(startBoard(), {});
    SearchLimits limits;
    limits.depth = 5;
    engine.go(limits);

    ASSERT_FALSE(error.has_value()) << (error.has_value() ? error->message : "");
    ASSERT_TRUE(bestMove.has_value());
    EXPECT_EQ(bestMove->move.from, tempo::core::Square::E2);
    ASSERT_FALSE(infos.empty());
    EXPECT_EQ(infos.front().depth.value_or(0), 5);

    engine.quit();
    EXPECT_FALSE(engine.isRunning());
}

TEST(CecpEngineIntegrationTest, MisbehaviorModesSurfaceTypedErrors) {
    const std::vector<std::pair<std::string, EngineErrorCode>> cases = {
        {"no_done", EngineErrorCode::HandshakeTimeout},
        {"no_bestmove", EngineErrorCode::SearchTimeout},
        {"crash_after_go", EngineErrorCode::Crashed},
        {"garbage_search", EngineErrorCode::ParseError}
    };

    for (const auto& [mode, expectedCode] : cases) {
        EngineDefinition definition = makeDefinition(mode);
        if (mode == "no_done") {
            // Long enough to start, because an engine that says nothing at all counts as an old one
            definition.timeoutPolicy.handshakeMs = 2000;
        }
        CecpEngine engine(definition);
        std::optional<EngineError> error;
        engine.errorOccurred.connect([&](const EngineError& engineError) { error = engineError; });

        engine.start();
        if (mode == "no_done") {
            ASSERT_TRUE(error.has_value()) << mode;
            EXPECT_EQ(error->code, expectedCode);
            EXPECT_FALSE(engine.isRunning());
            continue;
        }

        engine.setPosition(startBoard(), {});
        engine.go(SearchLimits{});
        ASSERT_TRUE(error.has_value()) << mode;
        EXPECT_EQ(error->code, expectedCode);
        EXPECT_FALSE(engine.isRunning());
    }
}

TEST(CecpParserTest, OnlyMovesCountAsMoves) {
    const auto board = startBoard();
    for (const char* line : {"Hello there", "book", "# e2e4 is good", "tellics hi", "Error (unknown command): easy"}) {
        EXPECT_EQ(parseCecpLine(line, board).kind, CecpParseResult::Kind::Ignore) << line;
    }
    for (const char* line : {"move e2e4", "move e4", "1. ... e2e4", "My move is: e2e4"}) {
        const auto parsed = parseCecpLine(line, board);
        ASSERT_EQ(parsed.kind, CecpParseResult::Kind::Move) << line;
        EXPECT_EQ(tempo::core::moveToUci(parsed.bestMove.move, board), "e2e4");
    }
}

TEST(CecpParserTest, ThinkingHasHundredthsMateScoresAndTheLine) {
    const auto board = startBoard();
    const auto info = parseCecpLine("12 -35 250 70000 14 900000 0\t1. e4 e5 2. Nf3 Nc6 *", board);
    ASSERT_EQ(info.kind, CecpParseResult::Kind::Info);
    EXPECT_EQ(info.info.timeMs.value_or(0), 2500U);
    EXPECT_EQ(info.info.score->value, -35);
    EXPECT_EQ(info.info.pv.size(), 4U);
    const auto mate = parseCecpLine("9 -100004 1 10 e2e4", board);
    EXPECT_EQ(mate.info.score->kind, SearchScoreKind::Mate);
    EXPECT_EQ(mate.info.score->value, -4);
}

/// An engine, what it was told and what it answered.
struct Session {
    explicit Session(const std::string& mode) : engine(makeDefinition(mode)) {
        engine.transcriptLineReceived.connect([this](const std::string& line) {
            if (line.rfind(">> ", 0) == 0 && line.rfind(">> ping", 0) != 0) {
                sent.push_back(line.substr(3));
            }
        });
        engine.infoReceived.connect([this](const SearchInfo& info) { infos.push_back(info); });
        engine.bestMoveReceived.connect([this](const BestMove& move) { best = move; });
        engine.errorOccurred.connect([this](const EngineError& engineError) { error = engineError; });
        engine.start();
        engine.newGame();
        sent.clear();
    }

    std::vector<std::string> takeSent() {
        return std::exchange(sent, {});
    }

    CecpEngine engine;
    std::vector<std::string> sent;
    std::vector<SearchInfo> infos;
    std::optional<BestMove> best;
    std::optional<EngineError> error;
};

using Lines = std::vector<std::string>;

SearchLimits clockLimits(int whiteMs, int blackMs, int incrementMs) {
    SearchLimits limits;
    limits.whiteTimeMs = whiteMs;
    limits.blackTimeMs = blackMs;
    limits.whiteIncrementMs = incrementMs;
    limits.blackIncrementMs = incrementMs;
    return limits;
}

TEST(CecpEngineIntegrationTest, GameIsToldMoveByMoveWithTheClocks) {
    Session session("plays");
    auto board = startBoard();
    session.engine.setPosition(board, {});
    session.engine.go(clockLimits(90000, 90000, 500));
    EXPECT_EQ(session.takeSent(), (Lines{"new", "force", "level 0 1:30 0.5", "time 9000", "otim 9000", "go"}));
    ASSERT_TRUE(session.best.has_value());
    EXPECT_EQ(tempo::core::moveToUci(session.best->move, board), "a2a3");

    board.makeMove(session.best->move);
    board.makeMove(tempo::core::moveFromUci("e7e5", board).value());
    session.engine.setPosition(board, {});
    session.engine.go(clockLimits(80000, 70000, 500));
    EXPECT_EQ(session.takeSent(), (Lines{"force", "usermove e7e5", "time 8000", "otim 7000", "go"}));

    // A move was taken back, so that the engine has to start over
    auto other = startBoard();
    other.makeMove(tempo::core::moveFromUci("d2d4", other).value());
    session.engine.setPosition(other, {});
    session.engine.go(clockLimits(80000, 70000, 0));
    EXPECT_EQ(
        session.takeSent(),
        (Lines{"new", "force", "usermove d2d4", "level 0 1:10 0", "time 7000", "otim 8000", "go"}));
    EXPECT_FALSE(session.error.has_value());
}

TEST(CecpEngineIntegrationTest, PositionsFromFenKeepTheirMoves) {
    Session session("plays");
    const std::string fen = "4k3/8/8/8/8/8/8/4K2R w K - 0 1";
    auto board = tempo::core::Board::fromFen(fen).value();
    board.makeMove(tempo::core::moveFromUci("h1h2", board).value());
    session.engine.setPosition(board, {});
    SearchLimits limits;
    limits.depth = 3;
    session.engine.go(limits);
    EXPECT_EQ(session.takeSent(), (Lines{"new", "force", "setboard " + fen, "usermove h1h2", "sd 3", "go"}));
    EXPECT_FALSE(session.error.has_value());
}

TEST(CecpEngineIntegrationTest, OldEnginesWithoutFeaturesCanPlay) {
    Session session("old");
    ASSERT_FALSE(session.error.has_value()) << session.error->message;
    auto board = startBoard();
    board.makeMove(tempo::core::moveFromUci("e2e4", board).value());
    session.engine.setPosition(board, {});
    session.engine.go(clockLimits(60000, 60000, 0));
    EXPECT_EQ(session.takeSent(), (Lines{"new", "force", "e2e4", "level 0 1 0", "time 6000", "otim 6000", "go"}));
    ASSERT_TRUE(session.best.has_value());
    EXPECT_EQ(tempo::core::moveToUci(session.best->move, board), "a7a5");

    // Such an engine can't be given a position
    session.engine.setPosition(tempo::core::Board::fromFen("4k3/8/8/8/8/8/8/4K2R w K - 0 1").value(), {});
    ASSERT_TRUE(session.error.has_value());
    EXPECT_EQ(session.error->code, EngineErrorCode::UnsupportedOption);
}

TEST(CecpEngineIntegrationTest, ShortMoveTimesNodesAndStopEndTheSearch) {
    Session session("thinks_until_stop");
    session.engine.setPosition(startBoard(), {});
    SearchLimits limits;
    limits.moveTimeMs = 300;
    const auto started = std::chrono::steady_clock::now();
    session.engine.go(limits);
    const auto elapsed = std::chrono::steady_clock::now() - started;
    EXPECT_GE(elapsed, std::chrono::milliseconds(200));
    EXPECT_LE(elapsed, std::chrono::milliseconds(300));
    EXPECT_TRUE(session.best.has_value());
    EXPECT_EQ(session.infos.front().score->kind, SearchScoreKind::Mate);

    session.best.reset();
    session.engine.setPosition(startBoard(), {});
    SearchLimits nodes;
    nodes.nodes = 5;
    session.engine.go(nodes);
    EXPECT_TRUE(session.best.has_value());
    EXPECT_FALSE(session.error.has_value());
}

TEST(CecpEngineIntegrationTest, AnalysisRunsUntilItIsStopped) {
    Session session("plays");
    session.engine.setPosition(startBoard(), {});
    SearchLimits limits;
    limits.infinite = true;
    int asked = 0;
    limits.stopRequested = [&asked] { return ++asked > 4; };
    session.engine.go(limits);
    EXPECT_EQ(session.takeSent(), (Lines{"new", "force", "analyze", "exit"}));
    ASSERT_EQ(session.infos.size(), 1U);
    EXPECT_EQ(session.infos.front().pv.size(), 2U);
    EXPECT_FALSE(session.best.has_value());
    // The engine can go on with a game after that
    session.engine.setPosition(startBoard(), {});
    session.engine.go(SearchLimits{});
    EXPECT_TRUE(session.best.has_value());
}

TEST(CecpEngineIntegrationTest, ResigningIsNotACrash) {
    Session session("resigns");
    session.engine.setPosition(startBoard(), {});
    session.engine.go(SearchLimits{});
    ASSERT_TRUE(session.error.has_value());
    EXPECT_EQ(session.error->code, EngineErrorCode::Resigned);
}

}  // namespace tempo::engine
