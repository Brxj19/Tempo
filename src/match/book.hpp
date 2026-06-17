#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/board.hpp"
#include "core/expected.hpp"

namespace tempo::match {

enum class BookSelectionMode : std::uint8_t {
    BestWeight,
    WeightedRandom
};

struct BookConfig {
    std::string path;
    BookSelectionMode selectionMode = BookSelectionMode::BestWeight;
    std::uint64_t seed = 0;
    std::optional<int> maxDepthPlies;
};

struct PolyglotBookEntry {
    std::uint64_t key = 0;
    tempo::core::Move move;
    std::uint16_t weight = 0;
    std::uint32_t learn = 0;
};

class PolyglotBook {
public:
    static tempo::core::Expected<PolyglotBook, std::string> load(std::string_view path);

    [[nodiscard]] static std::uint64_t hash(const tempo::core::Board& board);
    [[nodiscard]] static tempo::core::Expected<tempo::core::Move, std::string> decodeMove(
        std::uint16_t rawMove,
        const tempo::core::Board& board);

    [[nodiscard]] tempo::core::Expected<std::vector<PolyglotBookEntry>, std::string> entriesFor(
        const tempo::core::Board& board) const;
    [[nodiscard]] tempo::core::Expected<std::optional<tempo::core::Move>, std::string> chooseMove(
        const tempo::core::Board& board,
        const BookConfig& config,
        int currentPly) const;

private:
    struct RawEntry {
        std::uint64_t key = 0;
        std::uint16_t move = 0;
        std::uint16_t weight = 0;
        std::uint32_t learn = 0;
    };

    explicit PolyglotBook(std::vector<RawEntry> entries);

    std::vector<RawEntry> entries_;
};

}  // namespace tempo::match
