#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "core/board.hpp"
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
    definition.timeoutPolicy.handshakeMs = 500;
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
        CecpEngine engine(makeDefinition(mode));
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

}  // namespace tempo::engine
