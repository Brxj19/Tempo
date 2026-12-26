#include "tournament/tournament.hpp"

#include <algorithm>
#include <chrono>
#include <future>
#include <iterator>
#include <map>
#include <mutex>
#include <numeric>
#include <set>
#include <thread>
#include <utility>

#include <QFile>

#include "tournament/schedule.hpp"
#include "tournament/state_file.hpp"
#include "tournament/stats.hpp"

namespace tempo::tournament {
namespace {

constexpr std::chrono::milliseconds kLiveUpdateInterval(200);
/// Pairs of extra games for a knockout match without a winner. Some engines draw forever.
constexpr int kMaxTieBreaks = 3;

/// Takes the positions from the threads that play and gives them to the one that reports.
class LiveGames {
public:
    void put(LiveGame game) {
        const std::lock_guard<std::mutex> lock(mutex_);
        const int id = game.spec.id;
        newest_.insert_or_assign(id, std::move(game));
    }

    [[nodiscard]] std::vector<LiveGame> take() {
        const std::lock_guard<std::mutex> lock(mutex_);
        std::vector<LiveGame> games;
        games.reserve(newest_.size());
        for (auto& [id, game] : newest_) {
            games.push_back(std::move(game));
        }
        newest_.clear();
        return games;
    }

private:
    std::mutex mutex_;
    std::map<int, LiveGame> newest_;
};

tempo::match::StartPosition startPositionForSpec(
    const TournamentConfig& config,
    const GameSpec& spec,
    const std::optional<tempo::match::OpeningSuite>& openings) {
    tempo::match::StartPosition start = tempo::match::StartPosition::standard();
    if (!config.openings.enabled || !openings.has_value() || openings->empty()) {
        return start;
    }

    auto selected = tempo::match::selectOpening(
        *openings,
        static_cast<std::size_t>(spec.openingIndex < 0 ? spec.id : spec.openingIndex),
        config.openings.order,
        config.openings.reversedPairs,
        config.seed);
    if (!selected.hasValue()) {
        return start;
    }

    start.board = selected.value().position.board;
    start.history = selected.value().position.history;
    start.openingSource = selected.value().position.source;
    return start;
}

CompletedGame playGame(
    const TournamentConfig& config,
    const std::vector<TournamentParticipant>& participants,
    const GameSpec& spec,
    const std::optional<tempo::match::OpeningSuite>& openings,
    const std::atomic<bool>& stopRequested,
    LiveGames& live) {
    tempo::match::PlayerSpec white;
    white.kind = tempo::match::PlayerKind::Engine;
    white.name = participantName(participants[static_cast<std::size_t>(spec.whiteIndex)]);
    white.engineDefinition = participants[static_cast<std::size_t>(spec.whiteIndex)].engine;
    white.bookConfig = participants[static_cast<std::size_t>(spec.whiteIndex)].bookConfig;

    tempo::match::PlayerSpec black;
    black.kind = tempo::match::PlayerKind::Engine;
    black.name = participantName(participants[static_cast<std::size_t>(spec.blackIndex)]);
    black.engineDefinition = participants[static_cast<std::size_t>(spec.blackIndex)].engine;
    black.bookConfig = participants[static_cast<std::size_t>(spec.blackIndex)].bookConfig;

    const tempo::match::StartPosition start = startPositionForSpec(config, spec, openings);

    tempo::match::Game game(config.adjudication);
    int attempts = 0;
    while (true) {
        ++attempts;
        game = tempo::match::Game(config.adjudication);
        game.setInterruption([&stopRequested] {
            return stopRequested.load() ? tempo::match::Interruption::Stop : tempo::match::Interruption::None;
        });
        game.positionChanged.connect([&](const tempo::match::GameSnapshot& snapshot) {
            live.put({spec, start, snapshot});
        });
        game.start(white, black, config.timeControl, start);
        if (game.result().termination != tempo::match::GameTermination::EngineError ||
            config.crashPolicy != CrashPolicy::Recover ||
            attempts > config.recoverRetries || stopRequested.load()) {
            break;
        }
    }

    CompletedGame completed;
    completed.spec = spec;
    completed.startPosition = start;
    completed.result = game.result();
    completed.moves = game.moveRecords();
    completed.whiteParticipantIndex = spec.whiteIndex;
    completed.blackParticipantIndex = spec.blackIndex;

    completed.pgn = gameAsPgn(config, completed);
    return completed;
}

double participantScoreInMatch(const CompletedGame& game, int participantIndex) {
    if (game.result.outcome == tempo::match::GameOutcome::Draw) {
        return 0.5;
    }
    const bool participantIsWhite = game.whiteParticipantIndex == participantIndex;
    if ((participantIsWhite && game.result.outcome == tempo::match::GameOutcome::WhiteWin) ||
        (!participantIsWhite && game.result.outcome == tempo::match::GameOutcome::BlackWin)) {
        return 1.0;
    }
    return 0.0;
}

/// How many points `first` is ahead of `second` in their knockout match.
double knockoutLead(const std::vector<CompletedGame>& completedGames, int matchId, int first, int second) {
    double lead = 0.0;
    for (const CompletedGame& game : completedGames) {
        if (game.spec.matchId == matchId) {
            lead += participantScoreInMatch(game, first) - participantScoreInMatch(game, second);
        }
    }
    return lead;
}

/// The participants that play in the first round. The others, from the top of the list, start in the
/// second one, so that nobody has to be left over later.
std::size_t firstRoundPlayers(std::size_t participants) {
    std::size_t bracket = 1;
    while (bracket < participants) {
        bracket *= 2U;
    }
    return 2U * participants - bracket;
}

/// Players who had a free round meet winners of the first round, as long as there are some.
std::vector<int> secondRound(const std::vector<int>& free, const std::vector<int>& winners) {
    std::vector<int> players;
    for (std::size_t index = 0; index < std::max(free.size(), winners.size()); ++index) {
        if (index < free.size()) {
            players.push_back(free[index]);
        }
        if (index < winners.size()) {
            players.push_back(winners[index]);
        }
    }
    return players;
}

void refreshSnapshot(TournamentSnapshot& snapshot) {
    snapshot.standings = computeStandings(snapshot.config, snapshot.completedGames);
    snapshot.crosstable = computeCrosstable(snapshot.config, snapshot.completedGames);
    if (snapshot.config.participants.size() == 2U) {
        snapshot.matchStatistics = computeMatchStatistics(snapshot.completedGames, 0, 1);
        snapshot.sprt = computeSprtStatus(snapshot.completedGames, 0, 1, snapshot.config.sprt);
    } else {
        snapshot.matchStatistics = {};
        snapshot.sprt = {};
    }
    snapshot.completedGamesCount = static_cast<int>(snapshot.completedGames.size());
}

bool sprtDone(const TournamentSnapshot& snapshot) {
    return snapshot.config.sprt.enabled &&
        (snapshot.sprt.decision == SprtDecision::AcceptH0 ||
         snapshot.sprt.decision == SprtDecision::AcceptH1);
}

/// Returns what went wrong, because the tournament itself can go on.
std::optional<std::string> saveGame(const TournamentSnapshot& snapshot, const CompletedGame& completed) {
    std::optional<std::string> problem;
    if (!snapshot.config.pgnOutputPath.empty()) {
        QFile file(QString::fromStdString(snapshot.config.pgnOutputPath));
        if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text) ||
            file.write(QByteArray::fromStdString(completed.pgn + "\n")) < 0) {
            problem = "The game can't be written to the PGN file";
        }
    }
    if (!saveStateFile(snapshot.config, snapshot.completedGames)) {
        problem = "The state file can't be saved";
    }
    return problem;
}

void runRound(
    TournamentSnapshot& snapshot,
    std::atomic<bool>& stopRequested,
    tempo::engine::Signal<TournamentSnapshot>& updated,
    tempo::engine::Signal<CompletedGame>& gameFinished,
    tempo::engine::Signal<LiveGame>& gameUpdated,
    tempo::engine::Signal<std::string>& statusMessageSignal,
    const std::optional<tempo::match::OpeningSuite>& openings,
    const std::vector<GameSpec>& roundGames) {
    struct ActiveTask {
        GameSpec spec;
        std::future<CompletedGame> future;
    };

    LiveGames live;
    auto lastLiveUpdate = std::chrono::steady_clock::now();
    std::vector<ActiveTask> active;
    std::vector<GameSpec> pending = roundGames;
    std::set<int> completedIds;
    for (const CompletedGame& game : snapshot.completedGames) {
        completedIds.insert(game.spec.id);
    }

    auto launchIfPossible = [&]() {
        while (!pending.empty() &&
               static_cast<int>(active.size()) < std::max(1, snapshot.config.concurrency) &&
               !stopRequested.load() && !sprtDone(snapshot)) {
            const GameSpec spec = pending.front();
            pending.erase(pending.begin());
            if (completedIds.find(spec.id) != completedIds.end()) {
                continue;
            }
            RunningGame running;
            running.spec = spec;
            running.whiteParticipantIndex = spec.whiteIndex;
            running.blackParticipantIndex = spec.blackIndex;
            running.whiteName = participantName(snapshot.config.participants[static_cast<std::size_t>(spec.whiteIndex)]);
            running.blackName = participantName(snapshot.config.participants[static_cast<std::size_t>(spec.blackIndex)]);
            snapshot.runningGames.push_back(running);
            updated.notify(snapshot);

            active.push_back(ActiveTask{
                spec,
                std::async(
                    std::launch::async,
                    [&snapshot, &openings, &stopRequested, &live, spec]() {
                        return playGame(
                            snapshot.config, snapshot.config.participants, spec, openings, stopRequested, live);
                    })});
        }
    };

    launchIfPossible();
    while (!active.empty()) {
        bool processedCompletion = false;
        for (auto it = active.begin(); it != active.end();) {
            if (it->future.wait_for(std::chrono::milliseconds(5)) != std::future_status::ready) {
                ++it;
                continue;
            }

            CompletedGame completed = it->future.get();
            completedIds.insert(completed.spec.id);
            snapshot.runningGames.erase(
                std::remove_if(
                    snapshot.runningGames.begin(),
                    snapshot.runningGames.end(),
                    [&](const RunningGame& running) { return running.spec.id == completed.spec.id; }),
                snapshot.runningGames.end());

            // A game that was cut off has no result. It is played again when the tournament goes on.
            if (completed.result.termination == tempo::match::GameTermination::Stopped && stopRequested.load()) {
                updated.notify(snapshot);
                it = active.erase(it);
                processedCompletion = true;
                continue;
            }

            snapshot.completedGames.push_back(completed);
            const std::optional<std::string> problem = saveGame(snapshot, completed);
            refreshSnapshot(snapshot);
            gameFinished.notify(completed);
            updated.notify(snapshot);
            statusMessageSignal.notify(problem.value_or(completed.result.reason));

            it = active.erase(it);
            processedCompletion = true;
        }

        if (const auto now = std::chrono::steady_clock::now(); now - lastLiveUpdate >= kLiveUpdateInterval) {
            lastLiveUpdate = now;
            for (const LiveGame& game : live.take()) {
                gameUpdated.notify(game);
            }
        }

        if (stopRequested.load() || sprtDone(snapshot)) {
            pending.clear();
        }
        launchIfPossible();
        if (!processedCompletion) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
}

}  // namespace

Tournament::Tournament() = default;

void Tournament::start(const TournamentConfig& config) {
    stopRequested_.store(false);
    snapshot_ = {};
    snapshot_.config = config;

    const auto fail = [this](const std::string& message) {
        snapshot_.statusMessage = message;
        snapshot_.finished = true;
        updated.notify(snapshot_);
        statusMessage.notify(message);
    };

    if (config.participants.size() < 2U) {
        fail("A tournament requires at least two participants");
        return;
    }

    std::optional<tempo::match::OpeningSuite> openings;
    if (config.openings.enabled && !config.openings.path.empty()) {
        QFile file(QString::fromStdString(config.openings.path));
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            fail("Failed to open openings file");
            return;
        }
        const auto loaded = tempo::match::loadOpenings(
            file.readAll().toStdString(),
            config.openings.format,
            config.openings.maxPlies);
        if (!loaded.hasValue()) {
            fail(loaded.error());
            return;
        }
        openings = loaded.value();
    }

    auto playedBefore = loadStateFile(config);
    if (!playedBefore.hasValue()) {
        fail(playedBefore.error());
        return;
    }
    snapshot_.completedGames = std::move(playedBefore.value());
    refreshSnapshot(snapshot_);
    updated.notify(snapshot_);

    int nextGameId = 0;
    int nextMatchId = 0;
    std::string champion;
    const auto play = [&](const std::vector<GameSpec>& games) {
        runRound(snapshot_, stopRequested_, updated, gameFinished, gameUpdated, statusMessage, openings, games);
    };

    auto updateCounts = [&](const std::vector<GameSpec>& games) {
        if (!games.empty()) {
            nextGameId = std::max(nextGameId, games.back().id + 1);
            nextMatchId = std::max(nextMatchId, games.back().matchId + 1);
        }
        snapshot_.scheduledGames = std::max(snapshot_.scheduledGames, nextGameId);
    };

    if (config.type == TournamentType::RoundRobin) {
        auto schedule = generateRoundRobinSchedule(config, nextGameId, nextMatchId);
        if (!schedule.hasValue()) {
            fail(schedule.error());
            return;
        }
        updateCounts(schedule.value());
        play(schedule.value());
    } else if (config.type == TournamentType::Gauntlet) {
        auto schedule = generateGauntletSchedule(config, nextGameId, nextMatchId);
        if (!schedule.hasValue()) {
            fail(schedule.error());
            return;
        }
        updateCounts(schedule.value());
        play(schedule.value());
    } else if (config.type == TournamentType::Knockout) {
        std::vector<int> players(config.participants.size());
        std::iota(players.begin(), players.end(), 0);
        const std::size_t firstRound = firstRoundPlayers(players.size());
        std::vector<int> free(players.begin(), players.end() - static_cast<std::ptrdiff_t>(firstRound));
        players.erase(players.begin(), players.begin() + static_cast<std::ptrdiff_t>(free.size()));

        for (int round = 1; players.size() > 1U; ++round) {
            const int firstMatchId = nextMatchId;
            auto roundGames = generateKnockoutRound(config, players, round, nextGameId, nextMatchId);
            if (!roundGames.hasValue()) {
                fail(roundGames.error());
                return;
            }
            updateCounts(roundGames.value());
            play(roundGames.value());

            std::vector<int> winners;
            for (std::size_t index = 0; index + 1U < players.size() && !stopRequested_.load(); index += 2U) {
                const int first = players[index];
                const int second = players[index + 1U];
                const int matchId = firstMatchId + static_cast<int>(index / 2U);
                GameSpec last = roundGames.value()[(index / 2U + 1U) * static_cast<std::size_t>(config.gamesPerEncounter) - 1U];
                double lead = knockoutLead(snapshot_.completedGames, matchId, first, second);
                for (int extra = 0; lead == 0.0 && extra < kMaxTieBreaks && !stopRequested_.load(); ++extra) {
                    const std::vector<GameSpec> games = generateTieBreak(config, last, nextGameId);
                    last = games.back();
                    updateCounts(games);
                    play(games);
                    lead = knockoutLead(snapshot_.completedGames, matchId, first, second);
                }
                // Still no winner: the one that is higher in the list goes on
                winners.push_back(lead > 0.0 || (lead == 0.0 && first < second) ? first : second);
            }
            if (stopRequested_.load()) {
                break;
            }
            players = secondRound(free, winners);
            free.clear();
        }
        if (players.size() == 1U && !stopRequested_.load()) {
            champion = participantName(config.participants[static_cast<std::size_t>(players.front())]);
        }
    } else {
        if (config.participants.size() % 2U == 1U) {
            fail("Swiss pairing currently requires an even number of participants");
            return;
        }

        std::set<std::pair<int, int>> playedPairs;
        std::vector<int> byes;
        const int rounds = config.rounds > 0 ? config.rounds : static_cast<int>(config.participants.size()) - 1;
        for (int round = 1; round <= rounds && !stopRequested_.load(); ++round) {
            // Only the rounds before this one count, so that a resumed tournament gets the same pairs again
            std::vector<CompletedGame> earlierGames;
            std::copy_if(
                snapshot_.completedGames.begin(),
                snapshot_.completedGames.end(),
                std::back_inserter(earlierGames),
                [round](const CompletedGame& game) { return game.spec.round < round; });
            auto roundGames = generateSwissRound(
                config,
                computeStandings(config, earlierGames),
                playedPairs,
                &byes,
                round,
                nextGameId,
                nextMatchId);
            if (!roundGames.hasValue()) {
                fail(roundGames.error());
                return;
            }
            updateCounts(roundGames.value());
            play(roundGames.value());
            for (const GameSpec& game : roundGames.value()) {
                playedPairs.insert(std::minmax(game.whiteIndex, game.blackIndex));
            }
        }
    }

    snapshot_.runningGames.clear();
    snapshot_.finished = true;
    if (sprtDone(snapshot_)) {
        snapshot_.statusMessage = snapshot_.sprt.decision == SprtDecision::AcceptH1
            ? "SPRT accepted H1"
            : "SPRT accepted H0";
    } else if (stopRequested_.load()) {
        snapshot_.statusMessage = "Tournament stopped";
    } else {
        snapshot_.statusMessage =
            champion.empty() ? "Tournament complete" : "Tournament complete. " + champion + " wins";
    }
    updated.notify(snapshot_);
    statusMessage.notify(snapshot_.statusMessage);
}

void Tournament::stop() {
    stopRequested_.store(true);
}

const TournamentSnapshot& Tournament::snapshot() const {
    return snapshot_;
}

}  // namespace tempo::tournament
