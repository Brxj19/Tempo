#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/board.hpp"
#include "core/expected.hpp"
#include "match/game.hpp"

namespace tempo::pgn {

struct WriteOptions {
    bool includeAnnotations = false;
    bool includeTimeAnnotations = true;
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
};

struct TagPair {
    std::string name;
    std::string value;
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

[[nodiscard]] std::string write(const tempo::match::Game& game, const WriteOptions& options = {});
[[nodiscard]] std::string write(const GameRecord& game, const WriteOptions& options = {});
[[nodiscard]] std::string write(const ImportedGame& game);
[[nodiscard]] tempo::core::Expected<std::vector<ImportedGame>, PgnError> parse(
    std::string_view text);
[[nodiscard]] std::string writeEpd(const tempo::core::Board& board);
bool appendToFile(
    const tempo::match::Game& game,
    const std::string& path,
    const WriteOptions& options,
    std::string* errorMessage);

}  // namespace tempo::pgn
