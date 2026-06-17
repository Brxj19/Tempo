#pragma once

#include <vector>

#include "tournament/tournament.hpp"

namespace tempo::tournament {

[[nodiscard]] MatchStatistics computeMatchStatistics(
    const std::vector<CompletedGame>& completedGames,
    int firstParticipant,
    int secondParticipant);

[[nodiscard]] SprtStatus computeSprtStatus(
    const std::vector<CompletedGame>& completedGames,
    int firstParticipant,
    int secondParticipant,
    const SprtConfig& config);

[[nodiscard]] std::vector<StandingEntry> computeStandings(
    const TournamentConfig& config,
    const std::vector<CompletedGame>& completedGames);

[[nodiscard]] std::vector<std::vector<PairRecord>> computeCrosstable(
    const TournamentConfig& config,
    const std::vector<CompletedGame>& completedGames);

}  // namespace tempo::tournament
