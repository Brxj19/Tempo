#pragma once

#include <atomic>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/expected.hpp"
#include "engine/engine.hpp"
#include "match/adjudication.hpp"
#include "match/book.hpp"
#include "match/clock.hpp"
#include "match/game.hpp"
#include "match/openings.hpp"

namespace tempo::tournament {

enum class TournamentType : std::uint8_t {
    RoundRobin,
    Gauntlet,
    Knockout,
    Swiss
};

enum class CrashPolicy : std::uint8_t {
    LoseOnCrash,
    Recover
};

enum class SprtDecision : std::uint8_t {
    Continue,
    AcceptH0,
    AcceptH1
};

struct SprtConfig {
    bool enabled = false;
    double elo0 = 0.0;
    double elo1 = 5.0;
    double alpha = 0.05;
    double beta = 0.05;
    bool usePentanomial = false;
};

struct OpeningConfig {
    bool enabled = false;
    std::string path;
    tempo::match::OpeningFormat format = tempo::match::OpeningFormat::Epd;
    tempo::match::OpeningOrder order = tempo::match::OpeningOrder::Sequential;
    bool reversedPairs = false;
    int maxPlies = 0;
};

struct TournamentParticipant {
    std::string name;
    tempo::engine::EngineDefinition engine;
    std::optional<tempo::match::BookConfig> bookConfig;
};

struct TournamentConfig {
    TournamentType type = TournamentType::RoundRobin;
    std::vector<TournamentParticipant> participants;
    int gamesPerEncounter = 2;
    int rounds = 0;
    int concurrency = 1;
    tempo::match::TimeControl timeControl;
    tempo::match::AdjudicationConfig adjudication;
    OpeningConfig openings;
    CrashPolicy crashPolicy = CrashPolicy::LoseOnCrash;
    int recoverRetries = 1;
    std::string statePath;
    std::string pgnOutputPath;
    std::uint64_t seed = 0;
    SprtConfig sprt;
};

struct GameSpec {
    int id = 0;
    int whiteIndex = 0;
    int blackIndex = 0;
    int round = 1;
    int matchId = 0;
    /// The same for the two games that belong together: one with each color, from the same opening
    int pairId = 0;
    int openingIndex = -1;
    bool reversedPair = false;
    std::uint64_t seed = 0;
};

struct PairRecord {
    int wins = 0;
    int losses = 0;
    int draws = 0;
};

struct StandingEntry {
    int participantIndex = 0;
    std::string name;
    int games = 0;
    int wins = 0;
    int losses = 0;
    int draws = 0;
    double points = 0.0;
    double scorePercent = 0.0;
};

struct PentanomialCounts {
    int ww = 0;
    int wd = 0;
    int split = 0;
    int ld = 0;
    int ll = 0;
};

struct MatchStatistics {
    int wins = 0;
    int losses = 0;
    int draws = 0;
    int totalGames = 0;
    double score = 0.0;
    double scorePercent = 0.0;
    double drawRatio = 0.0;
    double eloDifference = 0.0;
    double eloError95 = 0.0;
    double los = 0.5;
};

struct SprtStatus {
    bool enabled = false;
    double llr = 0.0;
    double lowerBound = 0.0;
    double upperBound = 0.0;
    SprtDecision decision = SprtDecision::Continue;
    PentanomialCounts pentanomial;
};

struct CompletedGame {
    GameSpec spec;
    tempo::match::StartPosition startPosition;
    tempo::match::GameResult result;
    std::vector<tempo::match::MoveRecord> moves;
    std::string pgn;
    int whiteParticipantIndex = 0;
    int blackParticipantIndex = 0;
};

struct RunningGame {
    GameSpec spec;
    int whiteParticipantIndex = 0;
    int blackParticipantIndex = 0;
    std::string whiteName;
    std::string blackName;
};

/// A game of a running tournament as it stands now.
struct LiveGame {
    GameSpec spec;
    tempo::match::StartPosition startPosition;
    tempo::match::GameSnapshot game;
};

struct TournamentSnapshot {
    TournamentConfig config;
    std::vector<StandingEntry> standings;
    std::vector<std::vector<PairRecord>> crosstable;
    std::vector<RunningGame> runningGames;
    std::vector<CompletedGame> completedGames;
    MatchStatistics matchStatistics;
    SprtStatus sprt;
    int scheduledGames = 0;
    int completedGamesCount = 0;
    bool finished = false;
    std::string statusMessage;
};

class Tournament {
public:
    Tournament();

    void start(const TournamentConfig& config);
    /// Ends the tournament and the games that run. May be called from any thread.
    void stop();

    [[nodiscard]] const TournamentSnapshot& snapshot() const;

    tempo::engine::Signal<TournamentSnapshot> updated;
    tempo::engine::Signal<CompletedGame> gameFinished;
    /// The newest position of every running game, a few times per second.
    tempo::engine::Signal<LiveGame> gameUpdated;
    tempo::engine::Signal<std::string> statusMessage;

private:
    TournamentSnapshot snapshot_;
    std::atomic<bool> stopRequested_{false};
};

}  // namespace tempo::tournament
