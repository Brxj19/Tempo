#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/board.hpp"

namespace tempo::pgn {

/// The name that a position is known by, such as C50, "Italian Game".
struct OpeningName {
    std::string_view eco;
    std::string_view name;
};

/// The same number for the same pieces on the same squares, whichever pawn moved last.
[[nodiscard]] std::uint64_t positionKey(const tempo::core::Board& board);

/// The opening of this position, however it was reached. Nothing when it has no name.
[[nodiscard]] std::optional<OpeningName> openingNameAt(const tempo::core::Board& board);

/// The position is on the way to an opening with a name, or such an opening itself.
[[nodiscard]] bool isOpeningPosition(const tempo::core::Board& board);

/// The opening of a game at one of its positions: the name of that position, or else the newest one before it.
/// `positions` starts with the first position of the game.
[[nodiscard]] std::optional<OpeningName> openingNameOf(
    const std::vector<tempo::core::Board>& positions, std::size_t ply);

}  // namespace tempo::pgn
