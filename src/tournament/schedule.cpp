#include "tournament/schedule.hpp"

#include <algorithm>
#include <map>
#include <numeric>

namespace tempo::tournament {
namespace {

int colorParity(int lhs, int rhs, int cycle, int gameIndex) {
    return (lhs + rhs + cycle + gameIndex) & 1;
}

std::pair<int, int> orderedPair(int lhs, int rhs) {
    return lhs < rhs ? std::make_pair(lhs, rhs) : std::make_pair(rhs, lhs);
}

std::optional<std::string> validateParticipants(const TournamentConfig& config) {
    if (config.participants.size() < 2U) {
        return std::string("A tournament requires at least two participants");
    }
    if (config.gamesPerEncounter <= 0) {
        return std::string("gamesPerEncounter must be positive");
    }
    return std::nullopt;
}

std::vector<std::pair<int, int>> circlePairings(int participantCount, int roundIndex) {
    std::vector<int> order(participantCount);
    std::iota(order.begin(), order.end(), 0);
    if (participantCount % 2 == 1) {
        order.push_back(-1);
    }
    const int total = static_cast<int>(order.size());

    for (int rotation = 0; rotation < roundIndex; ++rotation) {
        std::rotate(order.begin() + 1, order.end() - 1, order.end());
    }

    std::vector<std::pair<int, int>> pairings;
    for (int index = 0; index < total / 2; ++index) {
        const int first = order[index];
        const int second = order[total - 1 - index];
        if (first >= 0 && second >= 0) {
            pairings.emplace_back(first, second);
        }
    }
    return pairings;
}

struct Encounter {
    int first = 0;
    int second = 0;
    int round = 1;
    /// Games that the two played against each other in earlier cycles
    int gamesBefore = 0;
    /// The opening pairs of this encounter are firstPair, firstPair + pairStep, ...
    int firstPair = 0;
    int pairStep = 1;
};

/// Both games of a pair get the same opening, with the colors changed. When the number of games is odd,
/// the last game of a cycle makes a pair with the first one of the next cycle.
void appendEncounterGames(
    std::vector<GameSpec>& games,
    const TournamentConfig& config,
    const Encounter& encounter,
    int& gameId,
    int& matchId) {
    const int localMatchId = matchId++;
    for (int gameIndex = 0; gameIndex < config.gamesPerEncounter; ++gameIndex) {
        const bool swapColors = colorParity(encounter.first, encounter.second, encounter.round, gameIndex) != 0;
        const int gameOfTheTwo = encounter.gamesBefore + gameIndex;
        GameSpec spec;
        spec.id = gameId++;
        spec.whiteIndex = swapColors ? encounter.second : encounter.first;
        spec.blackIndex = swapColors ? encounter.first : encounter.second;
        spec.round = encounter.round;
        spec.matchId = localMatchId;
        spec.pairId = encounter.firstPair + (gameOfTheTwo / 2) * encounter.pairStep;
        spec.openingIndex = config.openings.reversedPairs ? spec.pairId * 2 + gameOfTheTwo % 2 : spec.id;
        spec.reversedPair = config.openings.reversedPairs && gameOfTheTwo % 2 == 1;
        spec.seed = config.seed ^ static_cast<std::uint64_t>(spec.id);
        games.push_back(spec);
    }
}

/// For formats in which the same two seldom meet again.
int pairsPerMatch(const TournamentConfig& config) {
    return (config.gamesPerEncounter + 1) / 2;
}

std::vector<int> defaultSwissSeedOrder(const std::vector<StandingEntry>& standings) {
    std::vector<int> order;
    order.reserve(standings.size());
    for (const StandingEntry& entry : standings) {
        order.push_back(entry.participantIndex);
    }
    return order;
}

bool canPair(
    int participant,
    int opponent,
    const std::set<std::pair<int, int>>& playedPairs) {
    return playedPairs.find(orderedPair(participant, opponent)) == playedPairs.end();
}

bool backtrackSwiss(
    const std::vector<int>& orderedParticipants,
    std::size_t index,
    const std::set<std::pair<int, int>>& playedPairs,
    std::vector<bool>& used,
    std::vector<std::pair<int, int>>& result) {
    while (index < orderedParticipants.size() && used[index]) {
        ++index;
    }
    if (index >= orderedParticipants.size()) {
        return true;
    }

    used[index] = true;
    const int participant = orderedParticipants[index];
    for (std::size_t candidate = index + 1; candidate < orderedParticipants.size(); ++candidate) {
        if (used[candidate]) {
            continue;
        }
        const int opponent = orderedParticipants[candidate];
        if (!canPair(participant, opponent, playedPairs)) {
            continue;
        }

        used[candidate] = true;
        result.emplace_back(participant, opponent);
        if (backtrackSwiss(orderedParticipants, index + 1, playedPairs, used, result)) {
            return true;
        }
        result.pop_back();
        used[candidate] = false;
    }

    used[index] = false;
    return false;
}

}  // namespace

tempo::core::Expected<std::vector<GameSpec>, std::string> generateRoundRobinSchedule(
    const TournamentConfig& config,
    int startingGameId,
    int startingMatchId) {
    auto valid = validateParticipants(config);
    if (valid.has_value()) {
        return *valid;
    }

    std::vector<GameSpec> games;
    int gameId = startingGameId;
    int matchId = startingMatchId;
    const int participantCount = static_cast<int>(config.participants.size());
    const int roundsPerCycle = participantCount % 2 == 0 ? participantCount - 1 : participantCount;

    const int pairings = participantCount * (participantCount - 1) / 2;
    for (int cycle = 0; cycle < std::max(1, config.rounds); ++cycle) {
        int pairing = 0;
        for (int roundIndex = 0; roundIndex < roundsPerCycle; ++roundIndex) {
            const int roundNumber = cycle * roundsPerCycle + roundIndex + 1;
            for (const auto& [first, second] : circlePairings(participantCount, roundIndex)) {
                appendEncounterGames(
                    games,
                    config,
                    {first, second, roundNumber, cycle * config.gamesPerEncounter, pairing++, pairings},
                    gameId,
                    matchId);
            }
        }
    }

    return games;
}

tempo::core::Expected<std::vector<GameSpec>, std::string> generateGauntletSchedule(
    const TournamentConfig& config,
    int startingGameId,
    int startingMatchId) {
    auto valid = validateParticipants(config);
    if (valid.has_value()) {
        return *valid;
    }

    std::vector<GameSpec> games;
    int gameId = startingGameId;
    int matchId = startingMatchId;
    const int champion = 0;
    const int challengers = static_cast<int>(config.participants.size()) - 1;
    const int cycles = std::max(1, config.rounds);
    for (int cycle = 0; cycle < cycles; ++cycle) {
        for (int challenger = 1; challenger <= challengers; ++challenger) {
            appendEncounterGames(
                games,
                config,
                {champion, challenger, cycle + 1, cycle * config.gamesPerEncounter, challenger - 1, challengers},
                gameId,
                matchId);
        }
    }
    return games;
}

tempo::core::Expected<std::vector<GameSpec>, std::string> generateKnockoutRound(
    const TournamentConfig& config,
    const std::vector<int>& seeds,
    int round,
    int startingGameId,
    int startingMatchId) {
    if (seeds.size() < 2U) {
        return std::vector<GameSpec>{};
    }

    std::vector<GameSpec> games;
    int gameId = startingGameId;
    int matchId = startingMatchId;

    for (std::size_t index = 0; index + 1 < seeds.size(); index += 2U) {
        appendEncounterGames(
            games,
            config,
            {seeds[index], seeds[index + 1U], round, 0, matchId * pairsPerMatch(config), 1},
            gameId,
            matchId);
    }

    return games;
}

std::vector<GameSpec> generateTieBreak(const TournamentConfig& config, const GameSpec& lastGame, int startingGameId) {
    std::vector<GameSpec> games;
    for (int gameIndex = 0; gameIndex < 2; ++gameIndex) {
        GameSpec spec = lastGame;
        spec.id = startingGameId + gameIndex;
        if (gameIndex == 0) {
            std::swap(spec.whiteIndex, spec.blackIndex);
        }
        spec.pairId = lastGame.pairId + 1;
        spec.openingIndex = config.openings.reversedPairs ? spec.pairId * 2 + gameIndex : spec.id;
        spec.reversedPair = config.openings.reversedPairs && gameIndex == 1;
        spec.seed = config.seed ^ static_cast<std::uint64_t>(spec.id);
        games.push_back(spec);
    }
    return games;
}

tempo::core::Expected<std::vector<GameSpec>, std::string> generateSwissRound(
    const TournamentConfig& config,
    const std::vector<StandingEntry>& standings,
    const std::set<std::pair<int, int>>& playedPairs,
    std::vector<int>* byesAwarded,
    int round,
    int startingGameId,
    int startingMatchId) {
    if (standings.size() < 2U) {
        return std::string("Swiss pairing requires at least two participants");
    }

    std::vector<int> orderedParticipants = defaultSwissSeedOrder(standings);
    if (orderedParticipants.size() % 2U == 1U) {
        auto byeCandidate = orderedParticipants.end() - 1;
        if (byesAwarded != nullptr) {
            while (byeCandidate != orderedParticipants.begin() &&
                   std::find(byesAwarded->begin(), byesAwarded->end(), *byeCandidate) != byesAwarded->end()) {
                --byeCandidate;
            }
            byesAwarded->push_back(*byeCandidate);
        }
        orderedParticipants.erase(byeCandidate);
    }

    std::vector<bool> used(orderedParticipants.size(), false);
    std::vector<std::pair<int, int>> pairings;
    if (!backtrackSwiss(orderedParticipants, 0U, playedPairs, used, pairings)) {
        pairings.clear();
        for (std::size_t index = 0; index + 1 < orderedParticipants.size(); index += 2U) {
            pairings.emplace_back(orderedParticipants[index], orderedParticipants[index + 1U]);
        }
    }

    std::vector<GameSpec> games;
    int gameId = startingGameId;
    int matchId = startingMatchId;
    for (const auto& pairing : pairings) {
        appendEncounterGames(
            games,
            config,
            {pairing.first, pairing.second, round, 0, matchId * pairsPerMatch(config), 1},
            gameId,
            matchId);
    }
    return games;
}

}  // namespace tempo::tournament
