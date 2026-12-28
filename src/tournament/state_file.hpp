#pragma once

#include <string>
#include <vector>

#include "core/expected.hpp"
#include "tournament/tournament.hpp"

namespace tempo::tournament {

/// Reads the games that were already played. A missing file means that there are none.
/// It is an error when the file is damaged or belongs to another tournament.
[[nodiscard]] tempo::core::Expected<std::vector<CompletedGame>, std::string> loadStateFile(
    const TournamentConfig& config);

/// Replaces the file in one step, so that a crash can't leave half of it.
[[nodiscard]] bool saveStateFile(const TournamentConfig& config, const std::vector<CompletedGame>& games);

[[nodiscard]] std::string participantName(const TournamentParticipant& participant);

/// The game as PGN, the way the tournament writes it to its file.
[[nodiscard]] std::string gameAsPgn(const TournamentConfig& config, const CompletedGame& game);

}  // namespace tempo::tournament
