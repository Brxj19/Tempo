#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "core/board.hpp"
#include "core/notation.hpp"
#include "core/variant.hpp"
#include "engine/uci.hpp"

namespace tempo::engine {
namespace {

std::string mockEnginePath() {
    return std::string(TEMPO_TEST_BINARY_DIR) + "/tempo_mock_engine";
}

EngineDefinition makeDefinition(const std::string& mode = "normal") {
    EngineDefinition definition;
    definition.name = "mock-uci";
    definition.executablePath = mockEnginePath();
    definition.protocol = EngineProtocol::Uci;
    definition.arguments = {"uci", mode};
    // macOS checks a new program on its first start, which can take most of a second
    definition.timeoutPolicy.handshakeMs = 5000;
    definition.timeoutPolicy.readyMs = 150;
    definition.timeoutPolicy.searchMs = 150;
    definition.timeoutPolicy.quitMs = 150;
    definition.timeoutPolicy.ioPollMs = 20;
    return definition;
}

tempo::core::Board startBoard() {
    return tempo::core::standardRules().initialBoard();
}

}  // namespace

TEST(UciParserTest, ParsesInfoAndBestmoveLines) {
    const auto board = startBoard();
    const auto info = parseUciLine("info multipv 2 depth 5 seldepth 7 score cp 23 nodes 1000 nps 10000 time 10 pv e2e4 e7e5", board);
    ASSERT_EQ(info.kind, UciParseResult::Kind::Info);
    ASSERT_TRUE(info.info.multiPv.has_value());
    EXPECT_EQ(*info.info.multiPv, 2);
    ASSERT_TRUE(info.info.depth.has_value());
    EXPECT_EQ(*info.info.depth, 5);
    ASSERT_TRUE(info.info.score.has_value());
    EXPECT_EQ(info.info.score->value, 23);
    ASSERT_EQ(info.info.pv.size(), 2U);

    const auto bestMove = parseUciLine("bestmove e2e4 ponder e7e5", board);
    ASSERT_EQ(bestMove.kind, UciParseResult::Kind::BestMove);
    EXPECT_EQ(bestMove.bestMove.move.from, tempo::core::Square::E2);
    ASSERT_TRUE(bestMove.bestMove.ponder.has_value());
}

TEST(UciParserTest, MalformedCriticalLinesBecomeParseErrors) {
    const auto board = startBoard();
    const auto badOption = parseUciLine("option name Broken type spin default abc min x max 2");
    EXPECT_EQ(badOption.kind, UciParseResult::Kind::Option);

    const auto badBestMove = parseUciLine("bestmove ???", board);
    EXPECT_EQ(badBestMove.kind, UciParseResult::Kind::ParseError);

    const auto badInfo = parseUciLine("info depth nope", board);
    EXPECT_EQ(badInfo.kind, UciParseResult::Kind::ParseError);
}

TEST(UciEngineIntegrationTest, HandshakeOptionsAndSearchWorkAgainstMockEngine) {
    UciEngine engine(makeDefinition());
    std::vector<SearchInfo> infos;
    std::optional<BestMove> bestMove;
    std::optional<EngineError> error;

    engine.infoReceived.connect([&](const SearchInfo& info) { infos.push_back(info); });
    engine.bestMoveReceived.connect([&](const BestMove& move) { bestMove = move; });
    engine.errorOccurred.connect([&](const EngineError& engineError) { error = engineError; });

    engine.start();
    EXPECT_FALSE(error.has_value());
    EXPECT_TRUE(engine.isRunning());
    EXPECT_GE(engine.advertisedOptions().size(), 2U);
    EXPECT_EQ(engine.definition().detectedName, "Tempo Mock UCI");
    EXPECT_EQ(engine.definition().detectedAuthor, "OpenAI");

    engine.setOption("MultiPV", "2");
    engine.setOption("Hash", "64");
    engine.newGame();
    engine.setPosition(startBoard(), {});
    engine.go(SearchLimits{});

    EXPECT_FALSE(error.has_value());
    ASSERT_TRUE(bestMove.has_value());
    EXPECT_EQ(bestMove->move.from, tempo::core::Square::E2);
    ASSERT_FALSE(infos.empty());
    EXPECT_EQ(infos.front().depth.value_or(0), 5);
    EXPECT_EQ(infos.front().multiPv.value_or(0), 1);

    engine.quit();
    EXPECT_FALSE(engine.isRunning());
}

TEST(UciEngineIntegrationTest, MisbehaviorModesSurfaceTypedErrors) {
    const std::vector<std::pair<std::string, EngineErrorCode>> cases = {
        {"no_uciok", EngineErrorCode::HandshakeTimeout},
        {"no_readyok", EngineErrorCode::ReadyTimeout},
        {"no_bestmove", EngineErrorCode::SearchTimeout},
        {"crash_after_go", EngineErrorCode::Crashed},
        {"garbage_search", EngineErrorCode::ParseError}
    };

    for (const auto& [mode, expectedCode] : cases) {
        EngineDefinition definition = makeDefinition(mode);
        if (mode == "no_uciok") {
            definition.timeoutPolicy.handshakeMs = 150;
        }
        UciEngine engine(definition);
        std::optional<EngineError> error;
        engine.errorOccurred.connect([&](const EngineError& engineError) { error = engineError; });

        engine.start();
        if (mode == "no_uciok" || mode == "no_readyok") {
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

TEST(UciEngineIntegrationTest, TranscriptLoggingWritesExchangedLines) {
    const std::filesystem::path transcriptPath = std::filesystem::temp_directory_path() / "tempo_uci_transcript.log";
    EngineDefinition definition = makeDefinition();
    definition.transcriptEnabled = true;
    definition.transcriptPath = transcriptPath.string();

    UciEngine engine(definition);
    std::optional<EngineError> error;
    engine.errorOccurred.connect([&](const EngineError& engineError) { error = engineError; });

    engine.start();
    engine.setPosition(startBoard(), {});
    engine.go(SearchLimits{});
    engine.quit();

    EXPECT_FALSE(error.has_value());
    std::ifstream transcript(transcriptPath);
    ASSERT_TRUE(transcript.is_open());
    const std::string contents((std::istreambuf_iterator<char>(transcript)), std::istreambuf_iterator<char>());
    EXPECT_NE(contents.find(">> uci"), std::string::npos);
    EXPECT_NE(contents.find("<< uciok"), std::string::npos);
    EXPECT_NE(contents.find(">> go"), std::string::npos);
    EXPECT_NE(contents.find("<< bestmove e2e4 ponder e7e5"), std::string::npos);
}

TEST(EngineRegistryTest, RegistryJsonRoundTrips) {
    const std::filesystem::path registryPath = std::filesystem::temp_directory_path() / "tempo_engines.json";
    EngineDefinition definition = makeDefinition();
    definition.detectedName = "Tempo Mock UCI";
    definition.detectedAuthor = "OpenAI";
    definition.advertisedOptions.push_back(EngineOption{"Hash", EngineOptionType::Spin, 1, 1024, "16", {}});
    definition.storedOptionValues["Hash"] = "64";
    definition.transcriptEnabled = true;
    definition.transcriptPath = "/tmp/mock.log";

    std::string errorMessage;
    ASSERT_TRUE(EngineRegistry::save({definition}, registryPath.string(), &errorMessage)) << errorMessage;

    auto loaded = EngineRegistry::load(registryPath.string());
    ASSERT_TRUE(loaded.hasValue()) << loaded.error();
    ASSERT_EQ(loaded.value().size(), 1U);
    EXPECT_EQ(loaded.value().front().name, definition.name);
    EXPECT_EQ(loaded.value().front().detectedName, definition.detectedName);
    ASSERT_EQ(loaded.value().front().advertisedOptions.size(), 1U);
    EXPECT_EQ(loaded.value().front().advertisedOptions.front().name, "Hash");
    EXPECT_EQ(loaded.value().front().storedOptionValues["Hash"], "64");
    EXPECT_TRUE(loaded.value().front().transcriptEnabled);
}

TEST(UciEngineIntegrationTest, PositionFromFenIsSentWithTheMovesSinceThen) {
    UciEngine engine(makeDefinition());
    std::vector<std::string> positions;
    engine.transcriptLineReceived.connect([&](const std::string& line) {
        if (line.rfind(">> position ", 0) == 0) {
            positions.push_back(line.substr(12));
        }
    });
    engine.start();
    const std::string fen = "4k3/8/8/8/8/8/8/4K2R w K - 0 1";
    tempo::core::Board board = tempo::core::Board::fromFen(fen).value();
    engine.setPosition(board, {});
    std::vector<tempo::core::Move> moves;
    for (const char* uci : {"h1h2", "e8e7"}) {
        moves.push_back(tempo::core::moveFromUci(uci, board).value());
        board.makeMove(moves.back());
    }
    engine.setPosition(board, moves);
    engine.quit();
    ASSERT_EQ(positions.size(), 2U);
    EXPECT_EQ(positions[0], "fen " + fen);
    EXPECT_EQ(positions[1], "fen " + fen + " moves h1h2 e8e7");
}

}  // namespace tempo::engine
