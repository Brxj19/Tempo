#pragma once

#include <optional>
#include <string>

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

[[nodiscard]] std::string write(const tempo::match::Game& game, const WriteOptions& options = {});
[[nodiscard]] std::string writeEpd(const tempo::core::Board& board);
bool appendToFile(
    const tempo::match::Game& game,
    const std::string& path,
    const WriteOptions& options,
    std::string* errorMessage);

}  // namespace tempo::pgn
