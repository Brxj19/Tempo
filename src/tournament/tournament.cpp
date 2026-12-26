#include "tournament/tournament.hpp"

#include <algorithm>
#include <chrono>
#include <future>
#include <map>
#include <mutex>
#include <numeric>
#include <set>
#include <thread>
#include <utility>

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "pgn/pgn.hpp"
#include "tournament/schedule.hpp"
#include "tournament/stats.hpp"

namespace tempo::tournament {
namespace {

constexpr std::chrono::milliseconds kLiveUpdateInterval(200);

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

struct PersistedState {
    std::vector<CompletedGame> completedGames;
    std::vector<int> swissByes;
};

QJsonObject saveCompletedGame(const CompletedGame& game) {
    QJsonObject object;
    object["id"] = game.spec.id;
    object["whiteIndex"] = game.whiteParticipantIndex;
    object["blackIndex"] = game.blackParticipantIndex;
    object["round"] = game.spec.round;
    object["matchId"] = game.spec.matchId;
    object["resultOutcome"] = static_cast<int>(game.result.outcome);
    object["resultTermination"] = static_cast<int>(game.result.termination);
    object["reason"] = QString::fromStdString(game.result.reason);
    object["openingSource"] = QString::fromStdString(game.startPosition.openingSource);
    return object;
}

CompletedGame loadCompletedGame(const QJsonObject& object) {
    CompletedGame game;
    game.spec.id = object["id"].toInt();
    game.spec.round = object["round"].toInt(1);
    game.spec.matchId = object["matchId"].toInt();
    game.whiteParticipantIndex = object["whiteIndex"].toInt();
    game.blackParticipantIndex = object["blackIndex"].toInt();
    game.spec.whiteIndex = game.whiteParticipantIndex;
    game.spec.blackIndex = game.blackParticipantIndex;
    game.result.outcome = static_cast<tempo::match::GameOutcome>(object["resultOutcome"].toInt());
    game.result.termination = static_cast<tempo::match::GameTermination>(object["resultTermination"].toInt());
    game.result.reason = object["reason"].toString().toStdString();
    game.startPosition.openingSource = object["openingSource"].toString().toStdString();
    return game;
}

bool saveState(const std::string& path, const PersistedState& state) {
    if (path.empty()) {
        return true;
    }

    QJsonObject root;
    QJsonArray completed;
    for (const CompletedGame& game : state.completedGames) {
        completed.append(saveCompletedGame(game));
    }
    root["completedGames"] = completed;

    QJsonArray byes;
    for (int participant : state.swissByes) {
        byes.append(participant);
    }
    root["swissByes"] = byes;

    QFile file(QString::fromStdString(path));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return true;
}

PersistedState loadState(const std::string& path) {
    PersistedState state;
    if (path.empty()) {
        return state;
    }

    QFile file(QString::fromStdString(path));
    if (!file.open(QIODevice::ReadOnly)) {
        return state;
    }

    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        return state;
    }

    const QJsonObject root = document.object();
    for (const QJsonValue& value : root["completedGames"].toArray()) {
        if (value.isObject()) {
            state.completedGames.push_back(loadCompletedGame(value.toObject()));
        }
    }
    for (const QJsonValue& value : root["swissByes"].toArray()) {
        state.swissByes.push_back(value.toInt());
    }
    return state;
}

std::string participantName(const TournamentParticipant& participant) {
    if (!participant.name.empty()) {
        return participant.name;
    }
    return participant.engine.name.empty() ? participant.engine.detectedName : participant.engine.name;
}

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

    tempo::pgn::WriteOptions options;
    options.includeAnnotations = true;
    options.includeTimeAnnotations = false;
    completed.pgn = tempo::pgn::write(game, options);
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

std::vector<int> knockoutAdvancers(
    const std::vector<int>& seeds,
    int round,
    const std::vector<CompletedGame>& completedGames) {
    std::vector<int> advancers;
    std::map<int, std::vector<const CompletedGame*>> byMatch;
    for (const CompletedGame& game : completedGames) {
        if (game.spec.round == round) {
            byMatch[game.spec.matchId].push_back(&game);
        }
    }

    for (std::size_t index = 0; index + 1 < seeds.size(); index += 2U) {
        const int first = seeds[index];
        const int second = seeds[index + 1U];
        double firstScore = 0.0;
        double secondScore = 0.0;
        const auto found = std::find_if(byMatch.begin(), byMatch.end(), [&](const auto& entry) {
            return !entry.second.empty() &&
                ((entry.second.front()->whiteParticipantIndex == first &&
                  entry.second.front()->blackParticipantIndex == second) ||
                 (entry.second.front()->whiteParticipantIndex == second &&
                  entry.second.front()->blackParticipantIndex == first));
        });
        if (found != byMatch.end()) {
            for (const CompletedGame* game : found->second) {
                firstScore += participantScoreInMatch(*game, first);
                secondScore += participantScoreInMatch(*game, second);
            }
        }
        advancers.push_back(firstScore >= secondScore ? first : second);
    }

    if (seeds.size() % 2U == 1U) {
        advancers.push_back(seeds.back());
    }

    return advancers;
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

template <typename BuildRoundFn>
void runRound(
    TournamentSnapshot& snapshot,
    std::atomic<bool>& stopRequested,
    tempo::engine::Signal<TournamentSnapshot>& updated,
    tempo::engine::Signal<CompletedGame>& gameFinished,
    tempo::engine::Signal<LiveGame>& gameUpdated,
    tempo::engine::Signal<std::string>& statusMessageSignal,
    const std::optional<tempo::match::OpeningSuite>& openings,
    PersistedState& persisted,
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
               !stopRequested.load()) {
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
            persisted.completedGames.push_back(completed);
            if (!snapshot.config.pgnOutputPath.empty()) {
                QFile file(QString::fromStdString(snapshot.config.pgnOutputPath));
                if (file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
                    file.write(QByteArray::fromStdString(completed.pgn + "\n"));
                }
            }
            saveState(snapshot.config.statePath, persisted);
            refreshSnapshot(snapshot);
            gameFinished.notify(completed);
            updated.notify(snapshot);
            statusMessageSignal.notify(completed.result.reason);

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

    PersistedState persisted = loadState(config.statePath);
    snapshot_.completedGames = persisted.completedGames;
    refreshSnapshot(snapshot_);
    updated.notify(snapshot_);

    int nextGameId = 0;
    int nextMatchId = 0;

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
        runRound<void>(snapshot_, stopRequested_, updated, gameFinished, gameUpdated, statusMessage, openings, persisted, schedule.value());
    } else if (config.type == TournamentType::Gauntlet) {
        auto schedule = generateGauntletSchedule(config, nextGameId, nextMatchId);
        if (!schedule.hasValue()) {
            fail(schedule.error());
            return;
        }
        updateCounts(schedule.value());
        runRound<void>(snapshot_, stopRequested_, updated, gameFinished, gameUpdated, statusMessage, openings, persisted, schedule.value());
    } else if (config.type == TournamentType::Knockout) {
        std::vector<int> seeds(config.participants.size());
        std::iota(seeds.begin(), seeds.end(), 0);
        const int totalRounds = static_cast<int>(std::ceil(std::log2(static_cast<double>(config.participants.size()))));
        for (int round = 1; round <= totalRounds && seeds.size() > 1U && !stopRequested_.load(); ++round) {
            auto roundGames = generateKnockoutRound(config, seeds, round, nextGameId, nextMatchId);
            if (!roundGames.hasValue()) {
                fail(roundGames.error());
                return;
            }
            updateCounts(roundGames.value());
            runRound<void>(snapshot_, stopRequested_, updated, gameFinished, gameUpdated, statusMessage, openings, persisted, roundGames.value());
            seeds = knockoutAdvancers(seeds, round, snapshot_.completedGames);
        }
    } else {
        if (config.participants.size() % 2U == 1U) {
            fail("Swiss pairing currently requires an even number of participants");
            return;
        }

        std::set<std::pair<int, int>> playedPairs;
        for (const CompletedGame& game : snapshot_.completedGames) {
            playedPairs.insert(std::minmax(game.whiteParticipantIndex, game.blackParticipantIndex));
        }
        const int rounds = config.rounds > 0 ? config.rounds : static_cast<int>(config.participants.size()) - 1;
        for (int round = 1; round <= rounds && !stopRequested_.load(); ++round) {
            auto standings = computeStandings(config, snapshot_.completedGames);
            if (standings.empty()) {
                standings.reserve(config.participants.size());
                for (std::size_t index = 0; index < config.participants.size(); ++index) {
                    StandingEntry entry;
                    entry.participantIndex = static_cast<int>(index);
                    entry.name = participantName(config.participants[index]);
                    standings.push_back(entry);
                }
            }
            auto roundGames = generateSwissRound(
                config,
                standings,
                playedPairs,
                &persisted.swissByes,
                round,
                nextGameId,
                nextMatchId);
            if (!roundGames.hasValue()) {
                fail(roundGames.error());
                return;
            }
            updateCounts(roundGames.value());
            runRound<void>(snapshot_, stopRequested_, updated, gameFinished, gameUpdated, statusMessage, openings, persisted, roundGames.value());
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
        snapshot_.statusMessage = "Tournament complete";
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
