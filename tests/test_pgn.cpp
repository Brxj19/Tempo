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
    // macOS checks a new program on its first start, which can take most of a second
    definition.timeoutPolicy.handshakeMs = 5000;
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

std::vector<std::string> sansOf(const ImportedGame& game) {
    std::vector<std::string> sans;
    for (const ImportedMoveNode& node : game.mainline.moves) {
        sans.push_back(node.san);
    }
    return sans;
}

TEST(PgnTest, ImportReadsMovesAsOtherProgramsWriteThem) {
    const auto parsed = parse("1.e4! e5 2.Ngf3!? Nc6 3 Bb5 a6?! 4.Ba4 Nf6 5.0-0 +- 1-0");
    ASSERT_TRUE(parsed.hasValue()) << parsed.error().message;
    ASSERT_EQ(parsed.value().size(), 1U);
    const ImportedGame& game = parsed.value().front();
    EXPECT_EQ(sansOf(game), (std::vector<std::string>{"e4", "e5", "Nf3", "Nc6", "Bb5", "a6", "Ba4", "Nf6", "O-O"}));
    EXPECT_EQ(game.mainline.moves[0].nags, std::vector<int>({1}));
    EXPECT_EQ(game.mainline.moves[2].nags, std::vector<int>({5}));
    EXPECT_EQ(game.mainline.moves[5].nags, std::vector<int>({6}));
    EXPECT_EQ(game.resultToken, "1-0");
}

TEST(PgnTest, ImportReadsCommentsOfEveryKind) {
    const auto parsed = parse(
        "\xEF\xBB\xBF[Event \"The \\\"Big\\\" one\"]\r\n"
        "[White \"C:\\\\a\"]\r\n"
        "\r\n"
        "% a line for another program\r\n"
        "1. e4 ; best by test [really]\r\n"
        "e5 {open {brace} 2. Nf3\r\n"
        "{[%clk 0:01:00]}\r\n"
        "{two\r\nlines}\r\n"
        "Nc6 *\r\n");
    ASSERT_TRUE(parsed.hasValue()) << parsed.error().message;
    ASSERT_EQ(parsed.value().size(), 1U);
    const ImportedGame& game = parsed.value().front();
    EXPECT_EQ(game.tags[0].value, "The \"Big\" one");
    EXPECT_EQ(game.tags[1].value, "C:\\a");
    ASSERT_EQ(sansOf(game), (std::vector<std::string>{"e4", "e5", "Nf3", "Nc6"}));
    EXPECT_EQ(game.mainline.moves[0].comments, std::vector<std::string>({"best by test [really]"}));
    EXPECT_EQ(game.mainline.moves[1].comments, std::vector<std::string>({"open {brace"}));
    EXPECT_EQ(game.mainline.moves[2].comments, std::vector<std::string>({"[%clk 0:01:00]", "two lines"}));

    const auto again = parse(write(game));
    ASSERT_TRUE(again.hasValue()) << again.error().message;
    EXPECT_EQ(again.value().front().tags[0].value, "The \"Big\" one");
    expectSameVariation(game.mainline, again.value().front().mainline);
}

TEST(PgnTest, OneBadGameDoesNotHideTheOthers) {
    const std::string text =
        "[Event \"One\"]\n\n1. e4 e5 1-0\n\n"
        "[Event \"Two\"]\n\n1. e4 e5 2. Ke3 *\n\n"
        "[Event \"Three\"]\n\n1. d4 {no end\n\n"
        "[Event \"Four\"]\n\n1. c4 0-1\n"
        "1. d4 d5 1/2-1/2\n";
    const PgnFile file = readFile(text);
    EXPECT_EQ(file.gameCount, 5U);
    ASSERT_EQ(file.games.size(), 3U);
    EXPECT_EQ(file.games[0].resultToken, "1-0");
    EXPECT_EQ(file.games[1].tags.front().value, "Four");
    EXPECT_EQ(file.games[2].resultToken, "1/2-1/2");
    ASSERT_EQ(file.problems.size(), 2U);
    EXPECT_EQ(file.problems[0].gameIndex, 1U);
    EXPECT_EQ(file.problems[0].code, PgnErrorCode::IllegalSan);
    EXPECT_NE(file.problems[0].message.find("2. Ke3"), std::string::npos);
    EXPECT_EQ(file.problems[1].gameIndex, 2U);

    EXPECT_FALSE(parse(text).hasValue());
    EXPECT_FALSE(parse(" \n").hasValue());
}

TEST(PgnTest, ManyOpenBracketsAreAnErrorAndNotACrash) {
    std::string text;
    for (int count = 0; count < 100000; ++count) {
        text += "1. e4 (";
    }
    const PgnFile file = readFile(text);
    EXPECT_TRUE(file.games.empty());
    ASSERT_EQ(file.problems.size(), 1U);
    EXPECT_EQ(file.problems.front().code, PgnErrorCode::UnbalancedVariation);
}

}  // namespace
// REQ-PGN-01c: drawings use the commands that other chess programs know.
TEST(PgnTest, DrawingsAreReadAndWrittenInsideComments) {
    using tempo::core::Square;
    using tempo::pgn::DrawingColor;
    const auto drawings = tempo::pgn::drawingsFromComment("Good. [%csl Ge4,Rd5] [%cal Bg1f3, Yb1c3,Ga1a1,Xa1a2]");
    ASSERT_EQ(drawings.size(), 4U);
    EXPECT_TRUE(drawings[0].isCircle());
    EXPECT_EQ(drawings[1], (tempo::pgn::Drawing{DrawingColor::Red, Square::D5, Square::D5}));
    EXPECT_EQ(drawings[2], (tempo::pgn::Drawing{DrawingColor::Blue, Square::G1, Square::F3}));
    EXPECT_EQ(drawings[3].color, DrawingColor::Yellow);

    EXPECT_EQ(tempo::pgn::commentWithDrawings("Good.", drawings), "[%csl Ge4,Rd5][%cal Bg1f3,Yb1c3] Good.");
    EXPECT_EQ(tempo::pgn::commentWithDrawings("[%csl Ge4] Good. [%clk 0:01]", {}), "Good. [%clk 0:01]");
    EXPECT_TRUE(tempo::pgn::drawingsFromComment("[%csl Ge4").empty());
}

TEST(PgnTest, DrawingsOfAGameSurviveSavingAndOpening) {
    using tempo::core::Square;
    auto games = tempo::pgn::parse("[White \"A\"]\n\n{Start} 1. e4 {[%csl Ge4] Best} e5 {[%eval 0.2]} *");
    ASSERT_TRUE(games.hasValue());
    tempo::pgn::ImportedGame game = games.value().front();
    auto drawings = tempo::pgn::drawingsOf(game);
    ASSERT_EQ(drawings.size(), 3U);
    ASSERT_EQ(drawings[1].size(), 1U);

    drawings[0].push_back({tempo::pgn::DrawingColor::Green, Square::E2, Square::E4});
    drawings[1].clear();
    drawings[2].push_back({tempo::pgn::DrawingColor::Red, Square::E5, Square::E5});
    tempo::pgn::setDrawings(game, drawings);
    const std::string text = tempo::pgn::write(game);
    EXPECT_NE(text.find("{Best}"), std::string::npos) << text;
    EXPECT_NE(text.find("[%eval 0.2]"), std::string::npos) << text;
    const auto again = tempo::pgn::parse(text);
    ASSERT_TRUE(again.hasValue());
    EXPECT_EQ(tempo::pgn::drawingsOf(again.value().front()), drawings);
}

}  // namespace tempo::pgn
