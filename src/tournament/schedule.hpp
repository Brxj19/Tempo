#pragma once

#include <set>
#include <utility>
#include <vector>

#include "core/expected.hpp"
#include "tournament/tournament.hpp"

namespace tempo::tournament {

[[nodiscard]] tempo::core::Expected<std::vector<GameSpec>, std::string> generateRoundRobinSchedule(
    const TournamentConfig& config,
    int startingGameId,
    int startingMatchId);

[[nodiscard]] tempo::core::Expected<std::vector<GameSpec>, std::string> generateGauntletSchedule(
    const TournamentConfig& config,
    int startingGameId,
    int startingMatchId);

[[nodiscard]] tempo::core::Expected<std::vector<GameSpec>, std::string> generateKnockoutRound(
    const TournamentConfig& config,
    const std::vector<int>& seeds,
    int round,
    int startingGameId,
    int startingMatchId);

/// Two more games, one with each color, for a knockout match without a winner.
[[nodiscard]] std::vector<GameSpec> generateTieBreak(
    const TournamentConfig& config,
    const GameSpec& lastGame,
    int startingGameId);

[[nodiscard]] tempo::core::Expected<std::vector<GameSpec>, std::string> generateSwissRound(
    const TournamentConfig& config,
    const std::vector<StandingEntry>& standings,
    const std::set<std::pair<int, int>>& playedPairs,
    std::vector<int>* byesAwarded,
    int round,
    int startingGameId,
    int startingMatchId);

}  // namespace tempo::tournament
