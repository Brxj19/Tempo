#include "cli/run_model.hpp"

#include <algorithm>
#include <iomanip>
#include <sstream>

#include "match/clock.hpp"

namespace tempo::cli {
namespace {

std::string resultToken(const tempo::match::GameResult& result) {
    switch (result.outcome) {
    case tempo::match::GameOutcome::WhiteWin:
        return "1-0";
    case tempo::match::GameOutcome::BlackWin:
        return "0-1";
    case tempo::match::GameOutcome::Draw:
        return "1/2-1/2";
    case tempo::match::GameOutcome::Ongoing:
        return "*";
    }
    return "*";
}

void appendJsonString(std::ostringstream& stream, std::string_view key, std::string_view value) {
    stream << ",\"" << key << "\":\"" << jsonEscape(value) << "\"";
}

void appendJsonInt(std::ostringstream& stream, std::string_view key, int value) {
    stream << ",\"" << key << "\":" << value;
}

void appendSnapshotJson(std::ostringstream& stream, const RunSnapshot& snapshot) {
    appendJsonString(stream, "run_type", runTypeName(snapshot.type));
    appendJsonString(stream, "state", runStateName(snapshot.state));
    appendJsonString(stream, "mode", snapshot.modeName);
    appendJsonInt(stream, "total_games", snapshot.totalGames);
    appendJsonInt(stream, "completed_games", snapshot.completedGames);
    appendJsonInt(stream, "running_games", snapshot.runningGames);
    appendJsonInt(stream, "engine_count", snapshot.engineCount);
    appendJsonInt(stream, "concurrency", snapshot.concurrency);
    appendJsonInt(stream, "elapsed_seconds", snapshot.elapsedSeconds);
    if (snapshot.etaSeconds.has_value()) {
        appendJsonInt(stream, "eta_seconds", *snapshot.etaSeconds);
    }
    appendJsonString(stream, "time_control", snapshot.timeControl);
    appendJsonString(stream, "status", snapshot.statusMessage);
    stream << ",\"score\":{\"wins\":" << snapshot.matchStatistics.wins
           << ",\"losses\":" << snapshot.matchStatistics.losses
           << ",\"draws\":" << snapshot.matchStatistics.draws
           << ",\"elo\":" << std::fixed << std::setprecision(2) << snapshot.matchStatistics.eloDifference
           << ",\"error95\":" << snapshot.matchStatistics.eloError95
           << ",\"los\":" << snapshot.matchStatistics.los << "}";
    if (snapshot.sprt.enabled) {
        stream << ",\"sprt\":{\"llr\":" << std::fixed << std::setprecision(4) << snapshot.sprt.llr
               << ",\"lower\":" << snapshot.sprt.lowerBound
               << ",\"upper\":" << snapshot.sprt.upperBound << "}";
    }
}

}  // namespace

std::string runTypeName(RunType type) {
    switch (type) {
    case RunType::Match:
        return "match";
    case RunType::Tournament:
        return "tournament";
    case RunType::Perft:
        return "perft";
    case RunType::Pgn:
        return "pgn";
    }
    return "run";
}

std::string runStateName(RunState state) {
    switch (state) {
    case RunState::Starting:
        return "starting";
    case RunState::Running:
        return "running";
    case RunState::Paused:
        return "paused";
    case RunState::Stopping:
        return "stopping";
    case RunState::Completed:
        return "completed";
    case RunState::Failed:
        return "failed";
    }
    return "unknown";
}

std::string runEventName(RunEventType type) {
    switch (type) {
    case RunEventType::RunStarted:
        return "run_started";
    case RunEventType::Snapshot:
        return "snapshot";
    case RunEventType::GameStarted:
        return "game_started";
    case RunEventType::GameFinished:
        return "game_finished";
    case RunEventType::RunCompleted:
        return "run_completed";
    case RunEventType::Warning:
        return "warning";
    case RunEventType::Error:
        return "error";
    }
    return "event";
}

std::string jsonEscape(std::string_view text) {
    std::ostringstream stream;
    for (const char ch : text) {
        switch (ch) {
        case '\\':
            stream << "\\\\";
            break;
        case '"':
            stream << "\\\"";
            break;
        case '\n':
            stream << "\\n";
            break;
        case '\r':
            stream << "\\r";
            break;
        case '\t':
            stream << "\\t";
            break;
        default:
            stream << ch;
            break;
        }
    }
    return stream.str();
}

std::string toJsonLine(const RunEvent& event) {
    std::ostringstream stream;
    stream << "{\"type\":\"" << runEventName(event.type) << "\"";
    appendSnapshotJson(stream, event.snapshot);
    if (event.activeGame.has_value()) {
        stream << ",\"game\":{\"number\":" << event.activeGame->gameNumber
               << ",\"round\":" << event.activeGame->round
               << ",\"white\":\"" << jsonEscape(event.activeGame->white)
               << "\",\"black\":\"" << jsonEscape(event.activeGame->black) << "\"}";
    }
    if (event.completedGame.has_value()) {
        stream << ",\"game\":{\"number\":" << event.completedGame->gameNumber
               << ",\"white\":\"" << jsonEscape(event.completedGame->white)
               << "\",\"black\":\"" << jsonEscape(event.completedGame->black)
               << "\",\"result\":\"" << jsonEscape(event.completedGame->result)
               << "\",\"moves\":" << event.completedGame->moves
               << ",\"reason\":\"" << jsonEscape(event.completedGame->reason) << "\"}";
    }
    if (!event.message.empty()) {
        appendJsonString(stream, "message", event.message);
    }
    stream << "}";
    return stream.str();
}

RunSnapshot fromTournamentSnapshot(
    const tempo::tournament::TournamentSnapshot& snapshot,
    RunType type,
    std::chrono::steady_clock::time_point started) {
    RunSnapshot run;
    run.type = type;
    run.state = snapshot.finished ? RunState::Completed : RunState::Running;
    run.modeName = type == RunType::Match ? "match" : "tournament";
    run.totalGames = snapshot.scheduledGames;
    run.completedGames = snapshot.completedGamesCount;
    run.runningGames = static_cast<int>(snapshot.runningGames.size());
    run.engineCount = static_cast<int>(snapshot.config.participants.size());
    run.concurrency = snapshot.config.concurrency;
    run.timeControl = tempo::match::timeControlToPgn(snapshot.config.timeControl);
    run.statusMessage = snapshot.statusMessage;
    run.standings = snapshot.standings;
    run.matchStatistics = snapshot.matchStatistics;
    run.sprt = snapshot.sprt;
    run.elapsedSeconds = static_cast<int>(
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - started).count());
    if (snapshot.completedGamesCount > 0 && snapshot.scheduledGames > snapshot.completedGamesCount) {
        const double secondsPerGame =
            static_cast<double>(std::max(1, run.elapsedSeconds)) / static_cast<double>(snapshot.completedGamesCount);
        run.etaSeconds = static_cast<int>(
            secondsPerGame * static_cast<double>(snapshot.scheduledGames - snapshot.completedGamesCount));
    }
    for (const auto& game : snapshot.runningGames) {
        run.currentRound = std::max(run.currentRound, game.spec.round);
        run.activeGames.push_back(fromRunningGame(game));
    }
    return run;
}

ActiveGameSnapshot fromRunningGame(const tempo::tournament::RunningGame& game) {
    ActiveGameSnapshot snapshot;
    snapshot.gameNumber = game.spec.id + 1;
    snapshot.round = game.spec.round;
    snapshot.white = game.whiteName;
    snapshot.black = game.blackName;
    return snapshot;
}

CompletedGameSnapshot fromCompletedGame(
    const tempo::tournament::CompletedGame& game,
    const tempo::tournament::TournamentConfig& config) {
    CompletedGameSnapshot snapshot;
    snapshot.gameNumber = game.spec.id + 1;
    const auto whiteIndex = static_cast<std::size_t>(game.whiteParticipantIndex);
    const auto blackIndex = static_cast<std::size_t>(game.blackParticipantIndex);
    if (whiteIndex < config.participants.size()) {
        snapshot.white = config.participants[whiteIndex].name;
    }
    if (blackIndex < config.participants.size()) {
        snapshot.black = config.participants[blackIndex].name;
    }
    snapshot.result = resultToken(game.result);
    snapshot.moves = static_cast<int>(game.moves.size());
    snapshot.reason = game.result.reason;
    return snapshot;
}

}  // namespace tempo::cli
