#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "core/board.hpp"
#include "core/expected.hpp"

namespace tempo::match {

enum class TablebaseWdl : std::uint8_t {
    Loss,
    BlessedLoss,
    Draw,
    CursedWin,
    Win
};

class TablebaseProber {
public:
    virtual ~TablebaseProber() = default;

    [[nodiscard]] virtual std::optional<TablebaseWdl> probeWdl(
        const tempo::core::Board& board) const = 0;
};

struct TablebaseConfig {
    std::shared_ptr<TablebaseProber> prober;
    int pieceLimit = 0;
};

[[nodiscard]] int countPieces(const tempo::core::Board& board);
[[nodiscard]] tempo::core::Expected<std::shared_ptr<TablebaseProber>, std::string>
createSyzygyTablebaseProber(std::string_view path);

}  // namespace tempo::match
