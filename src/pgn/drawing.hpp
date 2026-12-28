#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/types.hpp"

namespace tempo::pgn {

enum class DrawingColor : std::uint8_t {
    Green,
    Red,
    Blue,
    Yellow
};

/// An arrow that someone drew on the board, or a circle when both squares are the same.
struct Drawing {
    DrawingColor color = DrawingColor::Green;
    tempo::core::Square from = tempo::core::Square::None;
    tempo::core::Square to = tempo::core::Square::None;

    [[nodiscard]] bool isCircle() const { return from == to; }
};

[[nodiscard]] bool operator==(const Drawing& lhs, const Drawing& rhs);

/// Reads the drawings of a PGN comment, such as "[%csl Ge4][%cal Rd1d8]", as other programs write them.
[[nodiscard]] std::vector<Drawing> drawingsFromComment(std::string_view comment);

/// The comment with its drawings replaced by these. The words stay.
[[nodiscard]] std::string commentWithDrawings(std::string_view comment, const std::vector<Drawing>& drawings);

}  // namespace tempo::pgn
