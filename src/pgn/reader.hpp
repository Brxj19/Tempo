#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tempo::pgn {

struct TagPair {
    std::string name;
    std::string value;
};

enum class TokenKind : std::uint8_t {
    Move,
    Comment,
    Nag,
    LParen,
    RParen,
    Result
};

struct Token {
    TokenKind kind = TokenKind::Move;
    std::string text;
    int nag = 0;
};

/// The text of one game, taken apart. The moves are not checked yet.
struct RawGame {
    std::vector<TagPair> tags;
    std::vector<Token> tokens;
    /// Set when the text of the game itself is broken, for example a comment without an end.
    std::optional<std::string> problem;
};

/// Splits a PGN file into its games. Move numbers and other decoration are left out.
[[nodiscard]] std::vector<RawGame> readRawGames(std::string_view text);

[[nodiscard]] std::optional<std::string> findTagValue(
    const std::vector<TagPair>& tags,
    std::string_view name);

}  // namespace tempo::pgn
