#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/board.hpp"
#include "core/expected.hpp"

namespace tempo::match {

enum class OpeningFormat {
    Epd,
    Pgn
};

enum class OpeningOrder {
    Sequential,
    SeededRandom
};

struct OpeningPosition {
    tempo::core::Board board;
    std::vector<tempo::core::Move> history;
    std::string source;
};

struct OpeningSelection {
    OpeningPosition position;
    bool reversedPair = false;
};

class OpeningSuite {
public:
    OpeningSuite() = default;
    explicit OpeningSuite(std::vector<OpeningPosition> positions);

    [[nodiscard]] bool empty() const;
    [[nodiscard]] std::size_t size() const;
    [[nodiscard]] const std::vector<OpeningPosition>& positions() const;

private:
    std::vector<OpeningPosition> positions_;
};

/// PGN for files named .pgn, otherwise EPD.
[[nodiscard]] OpeningFormat openingFormatForPath(std::string_view path);

[[nodiscard]] tempo::core::Expected<OpeningSuite, std::string> loadOpenings(
    std::string_view text,
    OpeningFormat format,
    int maxPlies);

[[nodiscard]] tempo::core::Expected<OpeningSelection, std::string> selectOpening(
    const OpeningSuite& suite,
    std::size_t gameIndex,
    OpeningOrder order,
    bool reversedPairing,
    std::uint64_t seed);

}  // namespace tempo::match
