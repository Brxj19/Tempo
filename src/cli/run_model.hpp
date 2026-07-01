#pragma once

#include <chrono>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "tournament/tournament.hpp"

namespace tempo::cli {

enum class RunType {
    Match,
    Tournament,
    Perft,
    Pgn
};

enum class RunState {
    Starting,
    Running,
    Paused,
    Stopping,
    Completed,
    Failed
};

enum class OutputFormat {
    Text,
    JsonLines
};

enum class ColorMode {
    Auto,
    Always,
    Never
};

enum class RunEventType {
    RunStarted,
    Snapshot,
    GameStarted,
    GameFinished,
    RunCompleted,
    Warning,
    Error
};

struct ActiveGameSnapshot {
    int gameNumber = 0;
    int round = 0;
    std::string white;
    std::string black;
};

struct CompletedGameSnapshot {
    int gameNumber = 0;
    std::string white;
    std::string black;
    std::string result;
    int moves = 0;
    std::string reason;
};

struct RunSnapshot {
    RunType type = RunType::Match;
    RunState state = RunState::Starting;
    std::string modeName;
    int totalGames = 0;
    int completedGames = 0;
    int runningGames = 0;
    int engineCount = 0;
    int concurrency = 1;
    int currentRound = 0;
    int elapsedSeconds = 0;
    std::optional<int> etaSeconds;
    std::string timeControl;
    std::string statusMessage;
    std::vector<ActiveGameSnapshot> activeGames;
    std::vector<tempo::tournament::StandingEntry> standings;
    tempo::tournament::MatchStatistics matchStatistics;
    tempo::tournament::SprtStatus sprt;
};

struct RunEvent {
    RunEventType type = RunEventType::Snapshot;
    RunSnapshot snapshot;
    std::optional<ActiveGameSnapshot> activeGame;
    std::optional<CompletedGameSnapshot> completedGame;
    std::string message;
};

[[nodiscard]] std::string runTypeName(RunType type);
[[nodiscard]] std::string runStateName(RunState state);
[[nodiscard]] std::string runEventName(RunEventType type);
[[nodiscard]] std::string jsonEscape(std::string_view text);
[[nodiscard]] std::string toJsonLine(const RunEvent& event);
[[nodiscard]] RunSnapshot fromTournamentSnapshot(
    const tempo::tournament::TournamentSnapshot& snapshot,
    RunType type,
    std::chrono::steady_clock::time_point started);
[[nodiscard]] ActiveGameSnapshot fromRunningGame(const tempo::tournament::RunningGame& game);
[[nodiscard]] CompletedGameSnapshot fromCompletedGame(
    const tempo::tournament::CompletedGame& game,
    const tempo::tournament::TournamentConfig& config);

}  // namespace tempo::cli
