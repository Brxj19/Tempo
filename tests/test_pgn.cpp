#include <string>
#include <vector>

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

void expectSameVariation(const ImportedVariation& lhs, const ImportedVariation& rhs) {
    ASSERT_EQ(lhs.leadingComments, rhs.leadingComments);
    ASSERT_EQ(lhs.moves.size(), rhs.moves.size());
    for (std::size_t index = 0; index < lhs.moves.size(); ++index) {
        EXPECT_EQ(lhs.moves[index].san, rhs.moves[index].san);
        EXPECT_EQ(lhs.moves[index].comments, rhs.moves[index].comments);
        EXPECT_EQ(lhs.moves[index].nags, rhs.moves[index].nags);
        ASSERT_EQ(lhs.moves[index].variations.size(), rhs.moves[index].variations.size());
        for (std::size_t variationIndex = 0;
             variationIndex < lhs.moves[index].variations.size();
             ++variationIndex) {
            expectSameVariation(
                lhs.moves[index].variations[variationIndex],
                rhs.moves[index].variations[variationIndex]);
        }
    }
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

TEST(PgnTest, ImportParsesCommentsNagsVariationsAndRoundTripsStably) {
    const std::string text =
        "[Event \"Import Test\"]\n"
        "[Result \"1-0\"]\n"
        "\n"
        "1. e4 {King pawn} e5 $1 2. Nf3 (2. Nc3 Nc6 {Vienna}) Nc6 3. Bb5 a6 1-0\n";

    auto parsed = parse(text);
    ASSERT_TRUE(parsed.hasValue()) << parsed.error().message;
    ASSERT_EQ(parsed.value().size(), 1U);

    const ImportedGame& game = parsed.value().front();
    EXPECT_EQ(game.resultToken, "1-0");
    ASSERT_EQ(game.mainline.moves.size(), 6U);
    EXPECT_EQ(game.mainline.moves[0].san, "e4");
    EXPECT_EQ(game.mainline.moves[0].comments, std::vector<std::string>({"King pawn"}));
    EXPECT_EQ(game.mainline.moves[1].nags, std::vector<int>({1}));
    ASSERT_EQ(game.mainline.moves[2].variations.size(), 1U);
    ASSERT_EQ(game.mainline.moves[2].variations[0].moves.size(), 2U);
    EXPECT_EQ(game.mainline.moves[2].variations[0].moves[0].san, "Nc3");
    EXPECT_EQ(
        game.mainline.moves[2].variations[0].moves[1].comments,
        std::vector<std::string>({"Vienna"}));

    const std::string exported = write(game);
    auto reparsed = parse(exported);
    ASSERT_TRUE(reparsed.hasValue()) << reparsed.error().message;
    ASSERT_EQ(reparsed.value().size(), 1U);
    EXPECT_EQ(reparsed.value().front().resultToken, "1-0");
    expectSameVariation(game.mainline, reparsed.value().front().mainline);
}

TEST(PgnTest, ImportParsesMultipleGames) {
    const std::string text =
        "[Event \"Game One\"]\n"
        "[Result \"1-0\"]\n"
        "\n"
        "1. e4 e5 1-0\n"
        "[Event \"Game Two\"]\n"
        "[Result \"0-1\"]\n"
        "\n"
        "1. d4 d5 0-1\n";

    auto parsed = parse(text);
    ASSERT_TRUE(parsed.hasValue()) << parsed.error().message;
    ASSERT_EQ(parsed.value().size(), 2U);
    EXPECT_EQ(parsed.value()[0].resultToken, "1-0");
    EXPECT_EQ(parsed.value()[1].resultToken, "0-1");
    EXPECT_EQ(parsed.value()[1].tags.front().value, "Game Two");
}

TEST(PgnTest, ImportReturnsStructuredErrorForMalformedPgn) {
    const std::string text =
        "[Event \"Broken\"]\n"
        "[Result \"*\"]\n"
        "\n"
        "1. e4 (1. d4 d5 *\n";

    auto parsed = parse(text);
    ASSERT_FALSE(parsed.hasValue());
    EXPECT_EQ(parsed.error().code, PgnErrorCode::UnbalancedVariation);
    EXPECT_FALSE(parsed.error().message.empty());
}

}  // namespace
}  // namespace tempo::pgn
