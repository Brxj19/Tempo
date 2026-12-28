#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/board.hpp"
#include "core/expected.hpp"
#include "match/game.hpp"
#include "pgn/drawing.hpp"
#include "pgn/reader.hpp"

namespace tempo::pgn {

struct WriteOptions {
    bool includeAnnotations = false;
    bool includeTimeAnnotations = true;
    /// The time that each move took and what was left on the clock, as [%emt] and [%clk].
    bool includeClocks = false;
    std::string event = "Tempo Match";
    std::string site = "Local";
    std::string round = "1";
    std::optional<std::string> dateOverride;
};

/// A game as it was played, for callers that don't run it themselves.
struct GameRecord {
    tempo::match::PlayerSpec white;
    tempo::match::PlayerSpec black;
    tempo::match::TimeControl timeControl;
    tempo::match::StartPosition startPosition;
    tempo::match::GameResult result;
    std::vector<tempo::match::MoveRecord> moves;
    /// What was drawn on the board: first for the start position, then after each move.
    std::vector<std::vector<Drawing>> drawings;
};

struct ImportedVariation;

struct ImportedMoveNode {
    tempo::core::Move move;
    std::string san;
    std::vector<int> nags;
    std::vector<std::string> comments;
    std::vector<ImportedVariation> variations;
};

struct ImportedVariation {
    std::vector<std::string> leadingComments;
    std::vector<ImportedMoveNode> moves;
};

struct ImportedGame {
    std::vector<TagPair> tags;
    tempo::core::Board initialBoard;
    ImportedVariation mainline;
    std::string resultToken = "*";
};

enum class PgnErrorCode {
    EmptyInput,
    InvalidTag,
    InvalidFen,
    UnexpectedToken,
    IllegalSan,
    UnbalancedVariation
};

struct PgnError {
    PgnErrorCode code = PgnErrorCode::UnexpectedToken;
    std::size_t gameIndex = 0;
    std::size_t tokenIndex = 0;
    std::string message;
};

/// The games of a PGN file that can be read, and what is wrong with the other ones.
struct PgnFile {
    std::vector<ImportedGame> games;
    std::vector<PgnError> problems;
    std::size_t gameCount = 0;
};

[[nodiscard]] std::string write(const tempo::match::Game& game, const WriteOptions& options = {});
[[nodiscard]] std::string write(const GameRecord& game, const WriteOptions& options = {});
[[nodiscard]] std::string write(const ImportedGame& game);
/// The game as it is written to a file.
[[nodiscard]] ImportedGame toImportedGame(const GameRecord& game, const WriteOptions& options = {});
/// The drawings of the main line: first of the start position, then after each move.
[[nodiscard]] std::vector<std::vector<Drawing>> drawingsOf(const ImportedGame& game);
/// Puts these in the place of the drawings that the game has. The words of its comments stay.
void setDrawings(std::vector<std::string>& comments, const std::vector<Drawing>& drawings);
[[nodiscard]] std::vector<Drawing> drawingsOf(const std::vector<std::string>& comments);
void setDrawings(ImportedGame& game, const std::vector<std::vector<Drawing>>& drawings);
[[nodiscard]] PgnFile readFile(std::string_view text);
/// Like readFile(), but one game with a problem is an error for all of them.
[[nodiscard]] tempo::core::Expected<std::vector<ImportedGame>, PgnError> parse(
    std::string_view text);
[[nodiscard]] std::string writeEpd(const tempo::core::Board& board);
bool appendToFile(
    const tempo::match::Game& game,
    const std::string& path,
    const WriteOptions& options,
    std::string* errorMessage);

}  // namespace tempo::pgn
