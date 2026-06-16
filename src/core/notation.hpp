#pragma once

#include <string>
#include <string_view>

#include "core/board.hpp"
#include "core/expected.hpp"

namespace tempo::core {

[[nodiscard]] std::string moveToSan(const Move& move, const Board& board);
[[nodiscard]] Expected<Move, std::string> moveFromSan(std::string_view san, const Board& board);

[[nodiscard]] std::string moveToUci(const Move& move, const Board& board);
[[nodiscard]] Expected<Move, std::string> moveFromUci(std::string_view uci, const Board& board);

[[nodiscard]] std::string moveToLan(const Move& move, const Board& board);
[[nodiscard]] Expected<Move, std::string> moveFromLan(std::string_view lan, const Board& board);

}  // namespace tempo::core
