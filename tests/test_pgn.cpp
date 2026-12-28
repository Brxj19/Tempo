#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "core/notation.hpp"
#include "core/variant.hpp"
#include "match/game.hpp"
#include "pgn/game_tree.hpp"
#include "pgn/note.hpp"
#include "pgn/opening_names.hpp"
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

std::vector<tempo::core::Board> positionsOf(const std::vector<std::string>& moves) {
    std::vector<tempo::core::Board> positions{tempo::core::standardRules().initialBoard()};
    for (const std::string& san : moves) {
        const auto move = tempo::core::moveFromSan(san, positions.back());
        EXPECT_TRUE(move.hasValue()) << san;
        positions.push_back(positions.back());
        positions.back().makeMove(move.value());
    }
    return positions;
}

std::string openingOf(const std::vector<std::string>& moves) {
    const auto name = openingNameOf(positionsOf(moves), moves.size());
    return name.has_value() ? std::string(name->eco) + ' ' + std::string(name->name) : std::string();
}

// REQ-GUI-02a
TEST(OpeningNameTest, FollowsTheGame) {
    EXPECT_EQ(openingOf({}), "");
    EXPECT_EQ(openingOf({"e4"}), "B00 King's Pawn Game");
    EXPECT_EQ(openingOf({"e4", "c5"}), "B20 Sicilian Defense");
    EXPECT_EQ(openingOf({"e4", "e5", "Nf3", "Nc6", "Bc4"}), "C50 Italian Game");
    // The name stays when the game leaves the known moves, and earlier positions keep their own.
    EXPECT_EQ(openingOf({"e4", "e5", "Nf3", "Nc6", "Bc4", "h5", "a3", "Rh6"}), "C50 Italian Game");
    const auto positions = positionsOf({"e4", "e5", "Nf3", "Nc6", "Bc4"});
    EXPECT_EQ(openingNameOf(positions, 1)->name, "King's Pawn Game");
    // Past the end is the last position.
    EXPECT_EQ(openingNameOf(positions, 99)->name, "Italian Game");
}

TEST(OpeningNameTest, OtherMoveOrdersAreTheSameOpening) {
    EXPECT_EQ(openingOf({"c4", "Nf6", "d4", "e6", "Nc3", "Bb4"}), "E20 Nimzo-Indian Defense");
    // Here another pawn made the last double step.
    EXPECT_EQ(openingOf({"d4", "e6", "e4", "d5"}), openingOf({"e4", "e6", "d4", "d5"}));
    EXPECT_EQ(openingOf({"Nc3", "e5", "e4"}), openingOf({"e4", "e5", "Nc3"}));
}

TEST(OpeningNameTest, IsWrittenToThePgnFile) {
    GameRecord game;
    game.startPosition = tempo::match::StartPosition::standard();
    tempo::core::Board board = game.startPosition.board;
    for (const char* san : {"e4", "c5"}) {
        tempo::match::MoveRecord record;
        record.side = board.sideToMove();
        record.move = tempo::core::moveFromSan(san, board).value();
        record.san = san;
        board.makeMove(record.move);
        game.moves.push_back(record);
    }
    const std::string text = write(game);
    EXPECT_NE(text.find("[ECO \"B20\"]"), std::string::npos) << text;
    EXPECT_NE(text.find("[Opening \"Sicilian Defense\"]"), std::string::npos);
}

// REQ-GUI-02a, REQ-PGN-01
TEST(GameTreeTest, VariationsSurviveAFile) {
    const std::string text =
        "[Event \"x\"]\n[Result \"1-0\"]\n\n"
        "1. e4 {[%cal Ge2e4]} e5 (1... c5 {Sicilian [%csl Gd4]} 2. Nf3 (2. Nc3 $1) 2... d6) 2. Nf3 (2. Nf3 Nc6 3. Bb5) 1-0\n";
    auto games = parse(text);
    ASSERT_TRUE(games.hasValue());
    ImportedGame game = games.value().front();
    std::vector<tempo::match::MoveRecord> moves;
    for (const ImportedMoveNode& node : game.mainline.moves) {
        tempo::match::MoveRecord record;
        record.move = node.move;
        moves.push_back(record);
    }
    GameTree tree;
    tree.setGame(game.initialBoard, moves);
    tree.addVariations(game.mainline);
    EXPECT_EQ(tree.gameLength(), 3);
    EXPECT_EQ(tree.triedNodes().size(), 6U);
    // A variation that repeats the last move of the game goes on after its end.
    const int after = *tree.next(tree.lastGameNode());
    EXPECT_EQ(tree.node(after).san, "Nc6");
    EXPECT_FALSE(tree.inGame(after));
    EXPECT_EQ(tree.lineEnd(tree.gameNode(1)), tree.lastGameNode());
    EXPECT_EQ(tree.node(tree.lineEnd(tree.lastGameNode())).san, "Bb5");
    EXPECT_EQ(tree.gameNodeBefore(after), tree.lastGameNode());

    ImportedGame again = game;
    tree.writeVariations(again.mainline);
    EXPECT_EQ(write(again), write(game));
}

TEST(GameTreeTest, KeepsWhatWasTriedWhileTheGameGoesOn) {
    const auto positions = positionsOf({"e4", "e5", "Nf3", "Nc6"});
    std::vector<tempo::match::MoveRecord> moves;
    for (const char* san : {"e4", "e5", "Nf3"}) {
        tempo::match::MoveRecord record;
        record.move = tempo::core::moveFromSan(san, positions[moves.size()]).value();
        moves.push_back(record);
    }
    const auto start = positions.front();
    GameTree tree;
    tree.setGame(start, moves);
    const auto play = [&](int from, const char* san) {
        return tree.add(from, tempo::core::moveFromSan(san, tree.node(from).board).value());
    };
    const int c5 = play(tree.gameNode(1), "c5");
    const int nc6 = play(tree.lastGameNode(), "Nc6");
    EXPECT_FALSE(tree.inGame(nc6));

    // The game takes a move that was tried already.
    tempo::match::MoveRecord record;
    record.move = tree.node(nc6).move;
    moves.push_back(record);
    tree.setGame(start, moves);
    EXPECT_TRUE(tree.inGame(nc6));
    EXPECT_EQ(tree.gameLength(), 4);

    // Moves that are taken back go away with what followed them, the rest stays.
    moves.resize(1);
    tree.setGame(start, moves);
    EXPECT_EQ(tree.gameLength(), 1);
    EXPECT_EQ(tree.existing(nc6), tree.gameNode(1));
    EXPECT_EQ(tree.existing(c5), c5);
    EXPECT_EQ(tree.variationStart(play(c5, "Nf3")), c5);

    tree.makeGame(c5);
    EXPECT_EQ(tree.gameLength(), 3);
    EXPECT_EQ(tree.remove(play(tree.lastGameNode(), "d6")), tree.lastGameNode());
    EXPECT_TRUE(tree.triedNodes().empty());

    // Another start is another game.
    const auto other = tempo::core::Board::fromFen("4k3/8/8/8/8/8/4P3/4K3 w - - 0 1");
    tree.setGame(other.value(), {});
    EXPECT_EQ(tree.gameLength(), 0);
    EXPECT_EQ(tree.existing(nc6), tree.kStart);
}

// The list is made by a script. Every line of it has to be playable.
// REQ-PGN-01b: a person's words and an engine's numbers share the comments of a move.
TEST(NoteTest, WordsAndCommandsStayApart) {
    std::vector<std::string> comments = {"[%clk 0:03:00] A trap", "+0.35/14 1.2s"};
    EXPECT_EQ(wordsOf(comments), "A trap");
    setWords(comments, " Better is {Nc3}\n");
    EXPECT_EQ(wordsOf(comments), "Better is (Nc3)");
    EXPECT_EQ(comments.front(), "[%clk 0:03:00]");
    setWords(comments, "");
    EXPECT_EQ(comments, (std::vector<std::string>{"[%clk 0:03:00]", "+0.35/14 1.2s"}));
}

TEST(OpeningNameTest, EveryLineOfTheListIsKnown) {
    struct Line {
        std::string_view eco;
        std::string_view name;
        std::string_view moves;
    };
    // constexpr, because thousands of objects made at run time take the compiler many minutes.
    static constexpr Line lines[] = {
#include "pgn/opening_names.inc"
    };
    EXPECT_GT(std::size(lines), 3800U);
    std::vector<std::string_view> renamed;
    for (const Line& line : lines) {
        tempo::core::Board board = tempo::core::standardRules().initialBoard();
        for (std::size_t at = 0; at < line.moves.size(); at += 4U) {
            const auto move = tempo::core::moveFromUci(line.moves.substr(at, 4U), board);
            ASSERT_TRUE(move.hasValue()) << line.name;
            board.makeMove(move.value());
        }
        const auto name = openingNameAt(board);
        ASSERT_TRUE(name.has_value()) << line.name;
        if (name->name != line.name || name->eco != line.eco) {
            renamed.push_back(line.name);
        }
    }
    // The same position as a line of the King's Gambit, which is the name that is shown.
    EXPECT_EQ(renamed, std::vector<std::string_view>{"Van Geet Opening: Nowokunski Gambit"});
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

// REQ-PGN-01b
TEST(PgnTest, ClockTimesAreWritten) {
    GameRecord game;
    game.timeControl.periods = {{0, 60000, false}};
    game.timeControl.incrementMs = 1000;
    game.startPosition.board = tempo::core::standardRules().initialBoard();
    tempo::match::MoveRecord move;
    move.move = tempo::core::moveFromSan("e4", game.startPosition.board).value();
    move.san = "e4";
    move.elapsedMs = 4250;
    game.moves.push_back(move);
    WriteOptions options;
    options.includeClocks = true;
    EXPECT_EQ(toImportedGame(game, options).mainline.moves[0].comments,
        std::vector<std::string>{"[%clk 0:00:56.7][%emt 0:00:04.2]"});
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
