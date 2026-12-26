#include "tournament/stats.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>

namespace tempo::tournament {
namespace {

constexpr double kEpsilon = 1e-9;
constexpr double kUnseenCount = 1e-3;
constexpr int kTiltSteps = 100;

double clampProbability(double value) {
    return std::max(1e-6, std::min(1.0 - 1e-6, value));
}

double scoreToElo(double score) {
    const double clamped = clampProbability(score);
    return -400.0 * std::log10((1.0 / clamped) - 1.0);
}

double expectedScoreFromElo(double elo) {
    return 1.0 / (1.0 + std::pow(10.0, -elo / 400.0));
}

double normalCdf(double value) {
    return 0.5 * (1.0 + std::erf(value / std::sqrt(2.0)));
}

double playerScore(
    const CompletedGame& game,
    int playerIndex) {
    if (game.result.outcome == tempo::match::GameOutcome::Draw) {
        return 0.5;
    }
    const bool playerIsWhite = game.whiteParticipantIndex == playerIndex;
    if ((playerIsWhite && game.result.outcome == tempo::match::GameOutcome::WhiteWin) ||
        (!playerIsWhite && game.result.outcome == tempo::match::GameOutcome::BlackWin)) {
        return 1.0;
    }
    return 0.0;
}

PentanomialCounts computePentanomial(
    const std::vector<CompletedGame>& completedGames,
    int firstParticipant,
    int secondParticipant) {
    PentanomialCounts counts;
    std::map<int, std::vector<double>> pairs;
    for (const CompletedGame& game : completedGames) {
        if ((game.whiteParticipantIndex == firstParticipant &&
             game.blackParticipantIndex == secondParticipant) ||
            (game.whiteParticipantIndex == secondParticipant &&
             game.blackParticipantIndex == firstParticipant)) {
            pairs[game.spec.pairId].push_back(playerScore(game, firstParticipant));
        }
    }

    for (const auto& [pairId, scores] : pairs) {
        // The other game of the pair is still running
        if (scores.size() != 2U) {
            continue;
        }
        const double total = scores[0] + scores[1];
        if (std::abs(total - 2.0) < kEpsilon) {
            ++counts.ww;
        } else if (std::abs(total - 1.5) < kEpsilon) {
            ++counts.wd;
        } else if (std::abs(total - 1.0) < kEpsilon) {
            ++counts.split;
        } else if (std::abs(total - 0.5) < kEpsilon) {
            ++counts.ld;
        } else {
            ++counts.ll;
        }
    }

    return counts;
}

struct ScoreShare {
    double score = 0.0;
    double share = 0.0;
};

/// Finds the most likely chances for each score if the real average were `mean`, given the shares that
/// were seen. They are share / (1 + (score - mean) * tilt); this returns the tilt.
double tiltForMean(const std::vector<ScoreShare>& shares, double mean) {
    double low = -1.0 / (shares.back().score - mean);
    double high = 1.0 / (mean - shares.front().score);
    for (int step = 0; step < kTiltSteps; ++step) {
        const double middle = (low + high) / 2.0;
        double sum = 0.0;
        for (const ScoreShare& entry : shares) {
            const double distance = entry.score - mean;
            sum += entry.share * distance / (1.0 + distance * middle);
        }
        (sum > 0.0 ? low : high) = middle;
    }
    return (low + high) / 2.0;
}

/// The log-likelihood ratio of the generalized SPRT. Unlike the usual shortcut with the variance it stays
/// right when there are only a few games, or when they all end the same way.
double logLikelihoodRatio(const std::vector<int>& counts, double mean0, double mean1) {
    std::vector<ScoreShare> shares;
    double total = 0.0;
    for (std::size_t index = 0; index < counts.size(); ++index) {
        // A score that was not seen yet is not impossible
        const double count = counts[index] > 0 ? static_cast<double>(counts[index]) : kUnseenCount;
        shares.push_back({static_cast<double>(index) / static_cast<double>(counts.size() - 1U), count});
        total += count;
    }
    for (ScoreShare& entry : shares) {
        entry.share /= total;
    }

    const double tilt0 = tiltForMean(shares, mean0);
    const double tilt1 = tiltForMean(shares, mean1);
    double ratio = 0.0;
    for (const ScoreShare& entry : shares) {
        ratio += entry.share *
            std::log((1.0 + (entry.score - mean0) * tilt0) / (1.0 + (entry.score - mean1) * tilt1));
    }
    return total * ratio;
}

}  // namespace

MatchStatistics computeMatchStatistics(
    const std::vector<CompletedGame>& completedGames,
    int firstParticipant,
    int secondParticipant) {
    MatchStatistics stats;
    std::vector<double> outcomes;

    for (const CompletedGame& game : completedGames) {
        const bool includesPair =
            (game.whiteParticipantIndex == firstParticipant &&
             game.blackParticipantIndex == secondParticipant) ||
            (game.whiteParticipantIndex == secondParticipant &&
             game.blackParticipantIndex == firstParticipant);
        if (!includesPair) {
            continue;
        }

        const double score = playerScore(game, firstParticipant);
        outcomes.push_back(score);
        if (score > 0.75) {
            ++stats.wins;
        } else if (score < 0.25) {
            ++stats.losses;
        } else {
            ++stats.draws;
        }
    }

    stats.totalGames = static_cast<int>(outcomes.size());
    if (outcomes.empty()) {
        return stats;
    }

    const double totalScore = std::accumulate(outcomes.begin(), outcomes.end(), 0.0);
    stats.score = totalScore / static_cast<double>(outcomes.size());
    stats.scorePercent = stats.score * 100.0;
    stats.drawRatio = static_cast<double>(stats.draws) / static_cast<double>(outcomes.size());
    stats.eloDifference = scoreToElo(stats.score);

    double variance = 0.0;
    for (double outcome : outcomes) {
        const double delta = outcome - stats.score;
        variance += delta * delta;
    }
    variance /= outcomes.size() > 1U ? static_cast<double>(outcomes.size() - 1U) : 1.0;
    const double standardError = std::sqrt(variance / static_cast<double>(outcomes.size()));
    const double lowerScore = clampProbability(stats.score - 1.96 * standardError);
    const double upperScore = clampProbability(stats.score + 1.96 * standardError);
    const double lowerElo = scoreToElo(lowerScore);
    const double upperElo = scoreToElo(upperScore);
    stats.eloError95 = std::max(std::abs(stats.eloDifference - lowerElo), std::abs(upperElo - stats.eloDifference));
    stats.los = standardError > 0.0
        ? normalCdf((stats.score - 0.5) / standardError)
        : (stats.score > 0.5 ? 1.0 : (stats.score < 0.5 ? 0.0 : 0.5));

    return stats;
}

SprtStatus computeSprtStatus(
    const std::vector<CompletedGame>& completedGames,
    int firstParticipant,
    int secondParticipant,
    const SprtConfig& config) {
    SprtStatus status;
    status.enabled = config.enabled;
    if (!config.enabled) {
        return status;
    }

    status.lowerBound = std::log(config.beta / (1.0 - config.alpha));
    status.upperBound = std::log((1.0 - config.beta) / config.alpha);
    status.pentanomial = computePentanomial(completedGames, firstParticipant, secondParticipant);

    // From the worst score to the best one
    std::vector<int> counts;
    if (config.usePentanomial) {
        const PentanomialCounts& pairs = status.pentanomial;
        counts = {pairs.ll, pairs.ld, pairs.split, pairs.wd, pairs.ww};
    } else {
        const MatchStatistics games = computeMatchStatistics(completedGames, firstParticipant, secondParticipant);
        counts = {games.losses, games.draws, games.wins};
    }
    if (std::accumulate(counts.begin(), counts.end(), 0) == 0) {
        return status;
    }
    status.llr = logLikelihoodRatio(counts, expectedScoreFromElo(config.elo0), expectedScoreFromElo(config.elo1));

    if (status.llr >= status.upperBound) {
        status.decision = SprtDecision::AcceptH1;
    } else if (status.llr <= status.lowerBound) {
        status.decision = SprtDecision::AcceptH0;
    }

    return status;
}

std::vector<StandingEntry> computeStandings(
    const TournamentConfig& config,
    const std::vector<CompletedGame>& completedGames) {
    std::vector<StandingEntry> standings;
    standings.reserve(config.participants.size());
    for (std::size_t index = 0; index < config.participants.size(); ++index) {
        StandingEntry entry;
        entry.participantIndex = static_cast<int>(index);
        entry.name = config.participants[index].name;
        standings.push_back(entry);
    }

    for (const CompletedGame& game : completedGames) {
        StandingEntry& white = standings[static_cast<std::size_t>(game.whiteParticipantIndex)];
        StandingEntry& black = standings[static_cast<std::size_t>(game.blackParticipantIndex)];
        ++white.games;
        ++black.games;
        switch (game.result.outcome) {
        case tempo::match::GameOutcome::WhiteWin:
            ++white.wins;
            ++black.losses;
            white.points += 1.0;
            break;
        case tempo::match::GameOutcome::BlackWin:
            ++black.wins;
            ++white.losses;
            black.points += 1.0;
            break;
        case tempo::match::GameOutcome::Draw:
            ++white.draws;
            ++black.draws;
            white.points += 0.5;
            black.points += 0.5;
            break;
        case tempo::match::GameOutcome::Ongoing:
            break;
        }
    }

    for (StandingEntry& entry : standings) {
        entry.scorePercent = entry.games > 0 ? (entry.points / static_cast<double>(entry.games)) * 100.0 : 0.0;
    }

    std::sort(standings.begin(), standings.end(), [](const StandingEntry& lhs, const StandingEntry& rhs) {
        if (std::abs(lhs.points - rhs.points) > kEpsilon) {
            return lhs.points > rhs.points;
        }
        if (lhs.wins != rhs.wins) {
            return lhs.wins > rhs.wins;
        }
        return lhs.participantIndex < rhs.participantIndex;
    });

    return standings;
}

std::vector<std::vector<PairRecord>> computeCrosstable(
    const TournamentConfig& config,
    const std::vector<CompletedGame>& completedGames) {
    std::vector<std::vector<PairRecord>> table(
        config.participants.size(),
        std::vector<PairRecord>(config.participants.size()));

    for (const CompletedGame& game : completedGames) {
        PairRecord& whiteRow = table[static_cast<std::size_t>(game.whiteParticipantIndex)]
                                    [static_cast<std::size_t>(game.blackParticipantIndex)];
        PairRecord& blackRow = table[static_cast<std::size_t>(game.blackParticipantIndex)]
                                    [static_cast<std::size_t>(game.whiteParticipantIndex)];
        switch (game.result.outcome) {
        case tempo::match::GameOutcome::WhiteWin:
            ++whiteRow.wins;
            ++blackRow.losses;
            break;
        case tempo::match::GameOutcome::BlackWin:
            ++whiteRow.losses;
            ++blackRow.wins;
            break;
        case tempo::match::GameOutcome::Draw:
            ++whiteRow.draws;
            ++blackRow.draws;
            break;
        case tempo::match::GameOutcome::Ongoing:
            break;
        }
    }

    return table;
}

}  // namespace tempo::tournament
