#include <string>

#include <gtest/gtest.h>

#include "match/game.hpp"
#include "pgn/pgn.hpp"

namespace tempo::pgn {
namespace {

tempo::engine::EngineDefinition makeDefinition(const std::string& name) {
    tempo::engine::EngineDefinition definition;
    definition.name = name;
    definition.executablePath = std::string(TEMPO_TEST_BINARY_DIR) + "/tempo_mock_engine";
    definition.protocol = tempo::engine::EngineProtocol::Uci;
    definition.arguments = {"uci", "deterministic"};
    definition.timeoutPolicy.handshakeMs = 200;
    definition.timeoutPolicy.readyMs = 200;
    definition.timeoutPolicy.searchMs = 200;
    definition.timeoutPolicy.quitMs = 200;
    definition.timeoutPolicy.ioPollMs = 20;
    return definition;
}

tempo::match::PlayerSpec makePlayer(const std::string& name) {
    tempo::match::PlayerSpec player;
    player.kind = tempo::match::PlayerKind::Engine;
    player.name = name;
    player.engineDefinition = makeDefinition(name);
    return player;
}

TEST(PgnTest, ExportIncludesRequiredTagsAndAnnotations) {
    tempo::match::AdjudicationConfig adjudication;
    adjudication.maxMoves = 2;
    tempo::match::Game game(adjudication);

    tempo::match::TimeControl timeControl;
    timeControl.fixedNodes = 512;

    auto start = tempo::match::StartPosition::standard();
    start.openingSource = "EPD#1";

    game.start(makePlayer("Mock White 1.0"), makePlayer("Mock Black 1.0"), timeControl, start);

    WriteOptions options;
    options.includeAnnotations = true;
    options.includeTimeAnnotations = false;
    options.dateOverride = "2026.06.16";

    const std::string text = write(game, options);
    EXPECT_NE(text.find("[Event \"Tempo Match\"]"), std::string::npos);
    EXPECT_NE(text.find("[White \"Mock White 1.0\"]"), std::string::npos);
    EXPECT_NE(text.find("[Black \"Mock Black 1.0\"]"), std::string::npos);
    EXPECT_NE(text.find("[TimeControl \"nodes/512\"]"), std::string::npos);
    EXPECT_NE(text.find("[OpeningSource \"EPD#1\"]"), std::string::npos);
    EXPECT_NE(text.find("[Termination \""), std::string::npos);
    EXPECT_NE(text.find("{"), std::string::npos);
    EXPECT_NE(text.find("1."), std::string::npos);
}

TEST(PgnTest, EpdExportUsesFourFenFieldsAndCountersAsOperations) {
    auto board = tempo::core::Board::fromFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 7 3");
    ASSERT_TRUE(board.hasValue());

    const std::string epd = writeEpd(board.value());
    EXPECT_EQ(epd, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - hmvc 7; fmvn 3;");
}

}  // namespace
}  // namespace tempo::pgn
