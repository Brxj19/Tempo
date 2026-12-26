#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include <io.h>
#define isatty _isatty
#define STDERR_FILENO 2
#else
#include <fcntl.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#endif

#include "cli/run_model.hpp"
#include "core/board.hpp"
#include "core/notation.hpp"
#include "core/variant.hpp"
#include "engine/option.hpp"
#include "match/adjudication.hpp"
#include "match/clock.hpp"
#include "pgn/pgn.hpp"
#include "tournament/stats.hpp"
#include "tournament/tournament.hpp"

#include <ftxui/dom/elements.hpp>

namespace {

constexpr int kExitOk = 0;
constexpr int kExitFatal = 1;
constexpr int kExitInterrupted = 2;
constexpr int kExitSprtH1 = 3;
constexpr int kExitSprtH0 = 4;

std::atomic<bool> gInterrupted = false;

void handleSignal(int) {
    gInterrupted.store(true);
}

enum class DisplayMode {
    Plain,
    Rich,
    Tui
};

struct CliOptions {
    std::string command;
    std::map<std::string, std::string> flags;
    std::vector<std::string> engines;
    std::vector<std::string> positionals;
};

struct Output {
    DisplayMode mode = DisplayMode::Plain;
    tempo::cli::OutputFormat format = tempo::cli::OutputFormat::Text;
    bool quiet = false;
    bool color = false;

    void line(const std::string& text) const {
        if (quiet) {
            return;
        }
        std::cerr << "[tempo-cli] " << text << '\n';
    }

    void event(const tempo::cli::RunEvent& event) const {
        if (format == tempo::cli::OutputFormat::JsonLines) {
            std::cout << tempo::cli::toJsonLine(event) << '\n';
        }
    }

    void progress(const std::string& text) const {
        if (quiet || format == tempo::cli::OutputFormat::JsonLines) {
            return;
        }
        if (mode == DisplayMode::Rich) {
            std::cerr << "\r\033[2K" << "[tempo-cli] " << text << std::flush;
        } else {
            line(text);
        }
    }

    void finishProgress() const {
        if (!quiet && mode == DisplayMode::Rich) {
            std::cerr << '\n';
        }
    }

    void tui(const std::string& text) const {
        if (quiet) {
            return;
        }
        if (mode == DisplayMode::Tui) {
            std::cerr << "\033[?1049h" << text << "\033[?1049l" << std::flush;
        } else {
            line(text);
        }
    }
};

struct TuiState {
    tempo::tournament::TournamentSnapshot snapshot;
    std::string lastGameLine;
    std::vector<std::string> eventLog;
    std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
    bool hasSnapshot = false;
    bool done = false;
    bool pauseRequested = false;
    bool showHelp = false;
    bool showLog = false;
    bool showDetails = false;
    int selectedGame = 0;
};

std::string formatSprt(const tempo::tournament::SprtStatus& sprt);
std::string resultToken(const tempo::match::GameResult& result);
std::string formatStandings(const std::vector<tempo::tournament::StandingEntry>& standings);

std::string ansi(std::string_view code, DisplayMode mode) {
    return mode == DisplayMode::Plain ? std::string() : "\033[" + std::string(code) + "m";
}

std::string cyan(DisplayMode mode) {
    return ansi("36", mode);
}

std::string green(DisplayMode mode) {
    return ansi("32", mode);
}

std::string reset(DisplayMode mode) {
    return ansi("0", mode);
}

std::string truncateTo(std::string text, std::size_t width) {
    if (text.size() <= width) {
        return text + std::string(width - text.size(), ' ');
    }
    if (width <= 1U) {
        return text.substr(0, width);
    }
    return text.substr(0, width - 1U) + "…";
}

std::string formatDuration(std::chrono::seconds seconds) {
    const auto total = seconds.count();
    const auto minutes = total / 60;
    const auto secs = total % 60;
    std::ostringstream stream;
    if (minutes > 0) {
        stream << minutes << "m";
        if (secs > 0) {
            stream << secs << "s";
        }
    } else {
        stream << secs << "s";
    }
    return stream.str();
}

std::string progressBar(int completed, int total, int width = 30) {
    const int safeTotal = std::max(1, total);
    const int filled = std::clamp((completed * width) / safeTotal, 0, width);
    std::string bar = "[";
    for (int index = 0; index < filled; ++index) {
        bar += "█";
    }
    for (int index = filled; index < width; ++index) {
        bar += "░";
    }
    bar += "]";
    return bar;
}

std::string etaText(const TuiState& state) {
    if (!state.hasSnapshot || state.snapshot.completedGamesCount <= 0 ||
        state.snapshot.scheduledGames <= state.snapshot.completedGamesCount) {
        return "ETA --";
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::steady_clock::now() - state.started);
    const double secondsPerGame =
        static_cast<double>(elapsed.count()) / static_cast<double>(state.snapshot.completedGamesCount);
    const int remainingGames = state.snapshot.scheduledGames - state.snapshot.completedGamesCount;
    return "ETA " + formatDuration(std::chrono::seconds(static_cast<int>(secondsPerGame * remainingGames)));
}

std::string sprtGauge(const tempo::tournament::SprtStatus& sprt, int width = 25) {
    if (width < 5 || sprt.upperBound <= sprt.lowerBound) {
        return "[────────────●────────────]";
    }
    const double normalized =
        (sprt.llr - sprt.lowerBound) / (sprt.upperBound - sprt.lowerBound);
    const int marker = std::clamp(static_cast<int>(normalized * (width - 1)), 0, width - 1);
    std::string gauge = "[";
    for (int index = 0; index < width; ++index) {
        gauge += index == marker ? "●" : "─";
    }
    gauge += "]";
    return gauge;
}

std::string tournamentTypeName(tempo::tournament::TournamentType type) {
    switch (type) {
    case tempo::tournament::TournamentType::RoundRobin:
        return "round-robin";
    case tempo::tournament::TournamentType::Gauntlet:
        return "gauntlet";
    case tempo::tournament::TournamentType::Knockout:
        return "knockout";
    case tempo::tournament::TournamentType::Swiss:
        return "swiss";
    }
    return "tournament";
}

struct TerminalSize {
    int columns = 80;
    int rows = 24;
};

TerminalSize terminalSize() {
    TerminalSize size;
#if !defined(_WIN32)
    winsize window{};
    if (ioctl(STDERR_FILENO, TIOCGWINSZ, &window) == 0) {
        if (window.ws_col > 0) {
            size.columns = window.ws_col;
        }
        if (window.ws_row > 0) {
            size.rows = window.ws_row;
        }
    }
#endif
    return size;
}

void pushTuiLog(TuiState* state, const std::string& line) {
    state->eventLog.push_back(line);
    if (state->eventLog.size() > 12U) {
        state->eventLog.erase(state->eventLog.begin());
    }
}

std::string renderTuiDashboard(const TuiState& state, bool matchMode) {
    std::ostringstream stream;
    const auto& snapshot = state.snapshot;
    const TerminalSize terminal = terminalSize();
    if (terminal.columns < 64 || terminal.rows < 16) {
        stream << "\033[H\033[2J";
        stream << "Tempo dashboard\n\n";
        stream << "Terminal too small for Tempo dashboard. Resize terminal or run without --tui.\n";
        stream << "Current: " << terminal.columns << "x" << terminal.rows << "  Minimum: 64x16\n";
        stream << "q quit · Ctrl+C stop\n";
        return stream.str();
    }
    const std::string title = matchMode ? "match" : tournamentTypeName(snapshot.config.type);
    const std::string tcText = state.hasSnapshot ? tempo::match::timeControlToPgn(snapshot.config.timeControl) : "--";
    const int engineCount = state.hasSnapshot ? static_cast<int>(snapshot.config.participants.size()) : 0;
    stream << "\033[H\033[2J";
    stream << "┌─ tempo-cli ───────────────────────────────────── v0.1 ─┐\n";
    stream << "│  " << truncateTo(title + "  ·  " + std::to_string(engineCount) + " engines  ·  tc " +
        tcText + "  ·  c=" + std::to_string(state.hasSnapshot ? snapshot.config.concurrency : 0), 55)
           << "│\n";
    stream << "└─────────────────────────────────────────────────────────┘\n\n";

    if (!state.hasSnapshot) {
        stream << "  STARTING\n";
        stream << "  Warming engines and preparing the schedule.\n\n";
        stream << "  q quit · Ctrl+C stop\n";
        return stream.str();
    }

    stream << "  " << (snapshot.finished ? "COMPLETE" : (state.pauseRequested ? "PAUSE REQUESTED" : "RUNNING")) << "  "
           << (snapshot.statusMessage.empty() ? "engines active" : snapshot.statusMessage) << "\n\n";

    if (!snapshot.runningGames.empty()) {
        stream << "  RUNNING\n";
        int row = 0;
        for (const auto& running : snapshot.runningGames) {
            const bool selected = row == state.selectedGame;
            stream << "  " << (selected ? "›" : " ") << "  game " << std::setw(3) << (running.spec.id + 1) << "   "
                   << truncateTo(running.whiteName, 12) << " vs "
                   << truncateTo(running.blackName, 12)
                   << "   round " << running.spec.round << '\n';
            ++row;
        }
        stream << '\n';
    }

    if (snapshot.config.participants.size() == 2U) {
        if (snapshot.sprt.enabled) {
            stream << "  SPRT   elo0=" << snapshot.config.sprt.elo0
                   << "  elo1=" << snapshot.config.sprt.elo1
                   << "  α=" << snapshot.config.sprt.alpha
                   << "  β=" << snapshot.config.sprt.beta
                   << "  model=" << (snapshot.config.sprt.usePentanomial ? "pentanomial" : "trinomial") << '\n';
            stream << "  LLR    " << std::fixed << std::setprecision(2) << snapshot.sprt.llr
                   << "  " << sprtGauge(snapshot.sprt)
                   << "  bounds [" << std::setprecision(2) << snapshot.sprt.lowerBound
                   << ", " << snapshot.sprt.upperBound << "]\n";
        }
        stream << "  Score  +" << snapshot.matchStatistics.wins
               << " −" << snapshot.matchStatistics.losses
               << " =" << snapshot.matchStatistics.draws
               << "   Elo " << std::showpos << std::fixed << std::setprecision(1)
               << snapshot.matchStatistics.eloDifference << std::noshowpos
               << " ±" << snapshot.matchStatistics.eloError95
               << "   LOS " << std::setprecision(1) << (snapshot.matchStatistics.los * 100.0) << "%";
        if (snapshot.sprt.enabled) {
            stream << "   "
                   << (snapshot.sprt.decision == tempo::tournament::SprtDecision::AcceptH1 ? "H1" :
                       snapshot.sprt.decision == tempo::tournament::SprtDecision::AcceptH0 ? "H0" : "open");
        }
        stream << "\n\n";
    } else {
        stream << "  STANDINGS           W    L    D   Pts   Elo±\n";
        int rank = 1;
        for (const auto& entry : snapshot.standings) {
            stream << "  " << std::setw(2) << rank++ << " "
                   << std::left << std::setw(15) << truncateTo(entry.name, 15)
                   << std::right << std::setw(5) << entry.wins
                   << std::setw(5) << entry.losses
                   << std::setw(5) << entry.draws
                   << std::setw(7) << std::fixed << std::setprecision(1) << entry.points
                   << std::setw(8) << " --" << '\n';
        }
        stream << '\n';
    }

    stream << "  PROGRESS  " << progressBar(snapshot.completedGamesCount, snapshot.scheduledGames, 28)
           << "  " << snapshot.completedGamesCount << '/' << snapshot.scheduledGames
           << "  " << etaText(state) << "\n\n";

    if (!state.lastGameLine.empty()) {
        stream << "  LAST\n  " << state.lastGameLine << "\n\n";
    }
    if (state.showDetails && !snapshot.runningGames.empty()) {
        const int index = std::clamp(state.selectedGame, 0, static_cast<int>(snapshot.runningGames.size()) - 1);
        const auto& running = snapshot.runningGames[static_cast<std::size_t>(index)];
        stream << "  DETAILS\n";
        stream << "  game=" << (running.spec.id + 1)
               << " white=" << running.whiteName
               << " black=" << running.blackName
               << " round=" << running.spec.round
               << " opening=" << running.spec.openingIndex << "\n\n";
    }
    if (state.showLog) {
        stream << "  EVENT LOG\n";
        for (const auto& line : state.eventLog) {
            stream << "  · " << truncateTo(line, 70) << '\n';
        }
        stream << '\n';
    }
    if (state.showHelp) {
        stream << "  HELP\n";
        stream << "  q safe stop · p pause request · r resume request · j/k select · d/Enter details · l log · Esc close\n\n";
    }
    stream << "  q quit · p pause · r resume · j/k select · d details · l log · ? help · Ctrl+C stop";
    if (state.done || snapshot.finished) {
        stream << " · finished";
    }
    stream << '\n';
    return stream.str();
}

std::string renderRichBanner(
    const tempo::tournament::TournamentConfig& config,
    bool matchMode,
    DisplayMode mode) {
    std::ostringstream stream;
    const std::string title = matchMode ? "match" : tournamentTypeName(config.type);
    stream << cyan(mode)
           << "╔═══════════════════════════════════════════════════════════╗\n"
           << "║  tempo-cli v0.1   ·   " << truncateTo(title, 12)
           << "·   concurrency " << std::setw(2) << config.concurrency << "          ║\n"
           << "╚═══════════════════════════════════════════════════════════╝\n"
           << reset(mode) << '\n';
    if (config.participants.size() >= 2U) {
        stream << "  " << config.participants[0].name << "  vs  " << config.participants[1].name;
    } else {
        stream << "  " << config.participants.size() << " engines";
    }
    stream << "      tc " << tempo::match::timeControlToPgn(config.timeControl)
           << "      " << (config.gamesPerEncounter * std::max(1, config.rounds)) << " games\n\n";
    return stream.str();
}

std::string renderRichProgress(const tempo::tournament::TournamentSnapshot& snapshot, bool matchMode) {
    std::ostringstream stream;
    stream << progressBar(snapshot.completedGamesCount, snapshot.scheduledGames, 30)
           << "  " << snapshot.completedGamesCount << "/" << snapshot.scheduledGames;
    if (matchMode && snapshot.config.participants.size() == 2U) {
        stream << "   Score +" << snapshot.matchStatistics.wins
               << " −" << snapshot.matchStatistics.losses
               << " =" << snapshot.matchStatistics.draws
               << "   Elo " << std::showpos << std::fixed << std::setprecision(1)
               << snapshot.matchStatistics.eloDifference << std::noshowpos
               << "   LOS " << std::setprecision(1) << (snapshot.matchStatistics.los * 100.0) << "%";
        if (snapshot.sprt.enabled) {
            stream << "   LLR " << std::setprecision(2) << snapshot.sprt.llr
                   << " [" << snapshot.sprt.lowerBound << "," << snapshot.sprt.upperBound << "]";
        }
    } else {
        stream << "   " << snapshot.runningGames.size() << " running";
    }
    return stream.str();
}

std::string renderRichFinal(const tempo::tournament::TournamentSnapshot& snapshot, bool matchMode, DisplayMode mode) {
    std::ostringstream stream;
    stream << '\n' << green(mode)
           << "╔═══════════════════════════════════════════════════════════╗\n"
           << "║  final summary                                           ║\n"
           << "╚═══════════════════════════════════════════════════════════╝\n"
           << reset(mode);
    stream << "  Status   " << (snapshot.statusMessage.empty() ? "complete" : snapshot.statusMessage) << '\n';
    stream << "  Games    " << snapshot.completedGamesCount << "/" << snapshot.scheduledGames << '\n';
    if (matchMode && snapshot.config.participants.size() == 2U) {
        stream << "  Score    +" << snapshot.matchStatistics.wins
               << " −" << snapshot.matchStatistics.losses
               << " =" << snapshot.matchStatistics.draws << '\n';
        stream << "  Elo      " << std::showpos << std::fixed << std::setprecision(1)
               << snapshot.matchStatistics.eloDifference << std::noshowpos
               << " ±" << snapshot.matchStatistics.eloError95
               << "   LOS " << std::setprecision(1) << (snapshot.matchStatistics.los * 100.0) << "%\n";
        if (snapshot.sprt.enabled) {
            stream << "  SPRT     " << formatSprt(snapshot.sprt) << '\n';
        }
    } else {
        stream << formatStandings(snapshot.standings) << '\n';
    }
    if (!snapshot.config.pgnOutputPath.empty()) {
        stream << "  PGN      " << snapshot.config.pgnOutputPath << '\n';
    }
    return stream.str();
}

std::string renderPlainScoreLine(const tempo::tournament::TournamentSnapshot& snapshot) {
    std::ostringstream stream;
    stream << "score | +" << snapshot.matchStatistics.wins
           << " -" << snapshot.matchStatistics.losses
           << " =" << snapshot.matchStatistics.draws
           << " | elo=" << std::fixed << std::setprecision(1) << snapshot.matchStatistics.eloDifference
           << " err=" << snapshot.matchStatistics.eloError95
           << " | los=" << std::setprecision(1) << (snapshot.matchStatistics.los * 100.0) << "%"
           << " | games=" << snapshot.completedGamesCount << "/" << snapshot.scheduledGames;
    if (snapshot.sprt.enabled) {
        stream << " | " << formatSprt(snapshot.sprt);
    }
    return stream.str();
}

std::string formatRunningPlain(const tempo::tournament::RunningGame& running) {
    std::ostringstream stream;
    stream << "game " << (running.spec.id + 1)
           << " started | white=" << running.whiteName
           << " | black=" << running.blackName
           << " | round=" << running.spec.round;
    return stream.str();
}

std::string formatCompletedPlain(
    const tempo::tournament::CompletedGame& game,
    const tempo::tournament::TournamentConfig& config) {
    std::ostringstream stream;
    stream << "game " << (game.spec.id + 1)
           << " finished | white=" << config.participants[static_cast<std::size_t>(game.whiteParticipantIndex)].name
           << " | black=" << config.participants[static_cast<std::size_t>(game.blackParticipantIndex)].name
           << " | result=" << resultToken(game.result)
           << " | moves=" << game.moves.size()
           << " | reason=\"" << game.result.reason << "\"";
    return stream.str();
}

std::string formatStandingsLine(const std::vector<tempo::tournament::StandingEntry>& standings) {
    std::ostringstream stream;
    stream << "crosstable";
    for (const auto& entry : standings) {
        stream << " | " << entry.name << ":"
               << entry.wins << "-" << entry.losses << "-" << entry.draws
               << "/" << std::fixed << std::setprecision(1) << entry.points;
    }
    return stream.str();
}

#if !defined(_WIN32)
class TerminalRawMode {
public:
    TerminalRawMode() {
        if (isatty(STDIN_FILENO) == 0) {
            return;
        }
        if (tcgetattr(STDIN_FILENO, &original_) != 0) {
            return;
        }
        termios raw = original_;
        raw.c_lflag &= static_cast<tcflag_t>(~(ICANON | ECHO));
        raw.c_cc[VMIN] = 0;
        raw.c_cc[VTIME] = 0;
        if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) != 0) {
            return;
        }
        originalFlags_ = fcntl(STDIN_FILENO, F_GETFL, 0);
        if (originalFlags_ >= 0) {
            (void)fcntl(STDIN_FILENO, F_SETFL, originalFlags_ | O_NONBLOCK);
        }
        enabled_ = true;
    }

    ~TerminalRawMode() {
        if (!enabled_) {
            return;
        }
        (void)tcsetattr(STDIN_FILENO, TCSANOW, &original_);
        if (originalFlags_ >= 0) {
            (void)fcntl(STDIN_FILENO, F_SETFL, originalFlags_);
        }
    }

private:
    termios original_{};
    int originalFlags_ = -1;
    bool enabled_ = false;
};

enum class TuiCommand {
    None,
    SafeStop,
    Pause,
    Resume,
    Down,
    Up,
    Details,
    Log,
    Help,
    CloseOverlay
};

TuiCommand readTuiCommand() {
    char ch = '\0';
    while (::read(STDIN_FILENO, &ch, 1) == 1) {
        if (ch == 'q' || ch == 'Q') {
            return TuiCommand::SafeStop;
        }
        if (ch == 'p' || ch == 'P') {
            return TuiCommand::Pause;
        }
        if (ch == 'r' || ch == 'R') {
            return TuiCommand::Resume;
        }
        if (ch == 'j' || ch == 'J') {
            return TuiCommand::Down;
        }
        if (ch == 'k' || ch == 'K') {
            return TuiCommand::Up;
        }
        if (ch == 'd' || ch == 'D' || ch == '\n' || ch == '\r') {
            return TuiCommand::Details;
        }
        if (ch == 'l' || ch == 'L') {
            return TuiCommand::Log;
        }
        if (ch == '?') {
            return TuiCommand::Help;
        }
        if (ch == '\033') {
            char sequence[2] = {'\0', '\0'};
            if (::read(STDIN_FILENO, sequence, 2) == 2 && sequence[0] == '[') {
                if (sequence[1] == 'B') {
                    return TuiCommand::Down;
                }
                if (sequence[1] == 'A') {
                    return TuiCommand::Up;
                }
            }
            return TuiCommand::CloseOverlay;
        }
    }
    return TuiCommand::None;
}
#else
class TerminalRawMode {
};

enum class TuiCommand {
    None,
    SafeStop,
    Pause,
    Resume,
    Down,
    Up,
    Details,
    Log,
    Help,
    CloseOverlay
};

TuiCommand readTuiCommand() {
    return TuiCommand::None;
}
#endif

std::vector<std::string> splitWords(std::string_view text) {
    std::vector<std::string> words;
    std::string current;
    char quote = '\0';
    for (char ch : text) {
        if ((ch == '\'' || ch == '"') && quote == '\0') {
            quote = ch;
            continue;
        }
        if (ch == quote) {
            quote = '\0';
            continue;
        }
        if (std::isspace(static_cast<unsigned char>(ch)) != 0 && quote == '\0') {
            if (!current.empty()) {
                words.push_back(current);
                current.clear();
            }
            continue;
        }
        current.push_back(ch);
    }
    if (!current.empty()) {
        words.push_back(current);
    }
    return words;
}

std::optional<std::string> readFile(const std::string& path, std::string* error) {
    std::ifstream file(path);
    if (!file) {
        if (error != nullptr) {
            *error = "failed to open " + path;
        }
        return std::nullopt;
    }
    std::ostringstream stream;
    stream << file.rdbuf();
    return stream.str();
}

bool writeTextFile(const std::string& path, std::string_view text, std::string* error) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) {
        if (error != nullptr) {
            *error = "failed to write " + path;
        }
        return false;
    }
    file << text;
    return true;
}

bool startsWith(std::string_view text, std::string_view prefix) {
    return text.substr(0U, prefix.size()) == prefix;
}

CliOptions parseCommandLine(int argc, char** argv) {
    CliOptions options;
    if (argc <= 1) {
        return options;
    }

    options.command = argv[1];
    for (int index = 2; index < argc; ++index) {
        std::string token = argv[index];
        if (!startsWith(token, "--")) {
            options.positionals.push_back(token);
            continue;
        }

        token.erase(0, 2);
        const std::size_t equals = token.find('=');
        std::string key = equals == std::string::npos ? token : token.substr(0, equals);
        std::string value = equals == std::string::npos ? std::string("true") : token.substr(equals + 1U);

        if (key == "engine") {
            std::vector<std::string> pieces;
            if (equals != std::string::npos && !value.empty()) {
                pieces.push_back(value);
            }
            while (index + 1 < argc && !startsWith(argv[index + 1], "--")) {
                pieces.push_back(argv[++index]);
            }
            std::ostringstream spec;
            for (std::size_t pieceIndex = 0; pieceIndex < pieces.size(); ++pieceIndex) {
                if (pieceIndex != 0U) {
                    spec << ' ';
                }
                spec << pieces[pieceIndex];
            }
            options.engines.push_back(spec.str());
            continue;
        }

        if ((key == "openings" || key == "adjudication" || key == "sprt") &&
            equals == std::string::npos) {
            std::vector<std::string> pieces;
            while (index + 1 < argc && !startsWith(argv[index + 1], "--")) {
                pieces.push_back(argv[++index]);
            }
            std::ostringstream spec;
            for (std::size_t pieceIndex = 0; pieceIndex < pieces.size(); ++pieceIndex) {
                if (pieceIndex != 0U) {
                    spec << ' ';
                }
                spec << pieces[pieceIndex];
            }
            value = spec.str();
        } else if (equals == std::string::npos && index + 1 < argc && !startsWith(argv[index + 1], "--") &&
                   key != "help" && key != "version" && key != "no-color" && key != "quiet" &&
                   key != "debug" && key != "tui" && key != "recover" && key != "resume" &&
                   key != "divide") {
            value = argv[++index];
        }
        options.flags[key] = value;
    }
    return options;
}

std::string flagValue(const CliOptions& options, const std::string& key, const std::string& fallback = {}) {
    const auto found = options.flags.find(key);
    return found == options.flags.end() ? fallback : found->second;
}

bool hasFlag(const CliOptions& options, const std::string& key) {
    return options.flags.find(key) != options.flags.end();
}

bool stderrIsTty() {
    return isatty(STDERR_FILENO) != 0;
}

tempo::cli::OutputFormat outputFormat(const CliOptions& options) {
    const std::string format = flagValue(options, "format", "text");
    if (format == "jsonl") {
        return tempo::cli::OutputFormat::JsonLines;
    }
    return tempo::cli::OutputFormat::Text;
}

tempo::cli::ColorMode colorMode(const CliOptions& options) {
    if (hasFlag(options, "no-color")) {
        return tempo::cli::ColorMode::Never;
    }
    const std::string mode = flagValue(options, "color", "auto");
    if (mode == "always") {
        return tempo::cli::ColorMode::Always;
    }
    if (mode == "never") {
        return tempo::cli::ColorMode::Never;
    }
    return tempo::cli::ColorMode::Auto;
}

bool colorEnabled(const CliOptions& options) {
    const tempo::cli::ColorMode mode = colorMode(options);
    if (mode == tempo::cli::ColorMode::Always) {
        return true;
    }
    if (mode == tempo::cli::ColorMode::Never) {
        return false;
    }
    return stderrIsTty() && std::getenv("NO_COLOR") == nullptr;
}

std::optional<std::string> validateGlobalOptions(const CliOptions& options) {
    const std::string format = flagValue(options, "format", "text");
    if (options.command != "pgn" && format != "text" && format != "jsonl") {
        return "invalid output format \"" + format +
            "\".\nExpected format: text or jsonl, for example: --format jsonl";
    }
    const std::string color = flagValue(options, "color", "auto");
    if (color != "auto" && color != "always" && color != "never") {
        return "invalid color mode \"" + color +
            "\".\nExpected values: auto, always, or never, for example: --color never";
    }
    return std::nullopt;
}

int intFlag(const CliOptions& options, const std::string& key, int fallback) {
    const std::string value = flagValue(options, key);
    if (value.empty()) {
        return fallback;
    }
    return std::atoi(value.c_str());
}

std::uint64_t uint64Flag(const CliOptions& options, const std::string& key, std::uint64_t fallback) {
    const std::string value = flagValue(options, key);
    if (value.empty()) {
        return fallback;
    }
    return static_cast<std::uint64_t>(std::strtoull(value.c_str(), nullptr, 10));
}

std::map<std::string, std::string> parseKeyValueSpec(std::string_view spec) {
    std::map<std::string, std::string> values;
    for (const std::string& word : splitWords(spec)) {
        const std::size_t equals = word.find('=');
        if (equals == std::string::npos) {
            continue;
        }
        values[word.substr(0, equals)] = word.substr(equals + 1U);
    }
    return values;
}

tempo::match::TimeControl parseTimeControl(const std::string& text, int moveMarginMs) {
    tempo::match::TimeControl tc;
    tc.moveMarginMs = moveMarginMs;
    if (text.empty()) {
        tc.fixedNodes = 1000;
        return tc;
    }
    if (text == "inf") {
        tc.infinite = true;
        return tc;
    }
    if (startsWith(text, "nodes=")) {
        tc.fixedNodes = static_cast<std::uint64_t>(std::strtoull(text.substr(6).c_str(), nullptr, 10));
        return tc;
    }
    if (startsWith(text, "nodes")) {
        tc.fixedNodes = static_cast<std::uint64_t>(std::strtoull(text.substr(5).c_str(), nullptr, 10));
        return tc;
    }
    if (startsWith(text, "sd")) {
        tc.fixedDepth = std::atoi(text.substr(2).c_str());
        return tc;
    }
    if (startsWith(text, "st")) {
        tc.fixedMoveTimeMs = static_cast<int>(std::atof(text.substr(2).c_str()) * 1000.0);
        return tc;
    }

    const std::size_t slash = text.find('/');
    const std::size_t plus = text.find('+');
    tempo::match::TimeControlPeriod period;
    period.repeating = true;
    if (slash != std::string::npos) {
        period.moves = std::atoi(text.substr(0, slash).c_str());
        const std::string timePart =
            plus == std::string::npos ? text.substr(slash + 1U) : text.substr(slash + 1U, plus - slash - 1U);
        period.timeMs = static_cast<int>(std::atof(timePart.c_str()) * 1000.0);
    } else {
        const std::string timePart = plus == std::string::npos ? text : text.substr(0, plus);
        period.timeMs = static_cast<int>(std::atof(timePart.c_str()) * 1000.0);
    }
    if (plus != std::string::npos) {
        tc.incrementMs = static_cast<int>(std::atof(text.substr(plus + 1U).c_str()) * 1000.0);
    }
    tc.periods.push_back(period);
    return tc;
}

std::optional<tempo::engine::EngineProtocol> parseProtocol(const std::string& text) {
    if (text == "xboard" || text == "cecp") {
        return tempo::engine::EngineProtocol::Cecp;
    }
    if (text == "uci" || text.empty()) {
        return tempo::engine::EngineProtocol::Uci;
    }
    return std::nullopt;
}

tempo::core::Expected<tempo::tournament::TournamentParticipant, std::string> parseEngineSpec(
    std::string_view spec,
    const tempo::match::TimeControl& globalTimeControl,
    int globalMoveMarginMs,
    bool debug) {
    const auto values = parseKeyValueSpec(spec);
    auto cmd = values.find("cmd");
    if (cmd == values.end() || cmd->second.empty()) {
        return std::string("engine spec is missing cmd=<path>");
    }

    tempo::engine::EngineDefinition definition;
    definition.executablePath = cmd->second;
    definition.name = values.count("name") != 0U ? values.at("name") : cmd->second;
    definition.workingDirectory = values.count("dir") != 0U ? values.at("dir") : std::string();
    definition.protocol = tempo::engine::EngineProtocol::Uci;
    if (values.count("proto") != 0U) {
        auto protocol = parseProtocol(values.at("proto"));
        if (!protocol.has_value()) {
            return std::string("unsupported engine protocol: " + values.at("proto"));
        }
        definition.protocol = *protocol;
    }
    definition.transcriptEnabled = debug;

    for (const std::string& word : splitWords(spec)) {
        const std::size_t equals = word.find('=');
        if (equals == std::string::npos) {
            continue;
        }
        const std::string key = word.substr(0, equals);
        const std::string value = word.substr(equals + 1U);
        if (key == "arg") {
            definition.arguments.push_back(value);
        } else if (startsWith(key, "option.")) {
            definition.storedOptionValues[key.substr(7U)] = value;
        }
    }

    tempo::tournament::TournamentParticipant participant;
    participant.name = definition.name;
    participant.engine = definition;
    if (values.count("book") != 0U) {
        tempo::match::BookConfig book;
        book.path = values.at("book");
        book.maxDepthPlies = values.count("bookdepth") != 0U ? std::atoi(values.at("bookdepth").c_str()) : 16;
        participant.bookConfig = book;
    }

    (void)globalTimeControl;
    (void)globalMoveMarginMs;
    return participant;
}

tempo::tournament::OpeningConfig parseOpenings(const std::string& spec) {
    tempo::tournament::OpeningConfig config;
    const auto values = parseKeyValueSpec(spec);
    if (values.count("file") == 0U) {
        return config;
    }
    config.enabled = true;
    config.path = values.at("file");
    config.format = tempo::match::openingFormatForPath(config.path);
    if (values.count("format") != 0U) {
        config.format = values.at("format") == "pgn"
            ? tempo::match::OpeningFormat::Pgn
            : tempo::match::OpeningFormat::Epd;
    }
    if (values.count("order") != 0U && values.at("order") == "random") {
        config.order = tempo::match::OpeningOrder::SeededRandom;
    }
    if (values.count("plies") != 0U) {
        config.maxPlies = std::atoi(values.at("plies").c_str());
    }
    config.reversedPairs = values.count("policy") == 0U || values.at("policy") != "single";
    return config;
}

tempo::match::AdjudicationConfig parseAdjudication(const std::string& spec) {
    tempo::match::AdjudicationConfig config;
    const auto values = parseKeyValueSpec(spec);
    if (values.count("draw.score") != 0U) {
        config.drawScoreThresholdCp = std::atoi(values.at("draw.score").c_str());
    }
    if (values.count("draw.moves") != 0U) {
        config.drawScoreMoves = std::atoi(values.at("draw.moves").c_str());
    }
    if (values.count("draw.minply") != 0U) {
        config.drawMinimumFullMoves = std::atoi(values.at("draw.minply").c_str()) / 2;
    }
    if (values.count("resign.score") != 0U) {
        config.resignScoreThresholdCp = std::atoi(values.at("resign.score").c_str());
    }
    if (values.count("resign.moves") != 0U) {
        config.resignScoreMoves = std::atoi(values.at("resign.moves").c_str());
    }
    if (values.count("maxmoves") != 0U) {
        config.maxMoves = std::atoi(values.at("maxmoves").c_str());
    }
    return config;
}

tempo::tournament::SprtConfig parseSprt(const std::string& spec) {
    tempo::tournament::SprtConfig config;
    config.enabled = !spec.empty();
    const auto values = parseKeyValueSpec(spec);
    if (values.count("elo0") != 0U) {
        config.elo0 = std::atof(values.at("elo0").c_str());
    }
    if (values.count("elo1") != 0U) {
        config.elo1 = std::atof(values.at("elo1").c_str());
    }
    if (values.count("alpha") != 0U) {
        config.alpha = std::atof(values.at("alpha").c_str());
    }
    if (values.count("beta") != 0U) {
        config.beta = std::atof(values.at("beta").c_str());
    }
    if (values.count("model") != 0U && values.at("model") == "pentanomial") {
        config.usePentanomial = true;
    }
    return config;
}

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

std::string formatSprt(const tempo::tournament::SprtStatus& sprt) {
    std::ostringstream stream;
    stream << "llr=" << std::fixed << std::setprecision(3) << sprt.llr
           << " bounds=[" << sprt.lowerBound << "," << sprt.upperBound << "]";
    if (sprt.decision == tempo::tournament::SprtDecision::AcceptH1) {
        stream << " decision=H1";
    } else if (sprt.decision == tempo::tournament::SprtDecision::AcceptH0) {
        stream << " decision=H0";
    } else {
        stream << " decision=open";
    }
    return stream.str();
}

std::string formatStandings(const std::vector<tempo::tournament::StandingEntry>& standings) {
    std::ostringstream stream;
    stream << "standings";
    for (const auto& entry : standings) {
        stream << "\n  " << entry.name << " W=" << entry.wins << " L=" << entry.losses
               << " D=" << entry.draws << " Pts=" << std::fixed << std::setprecision(1) << entry.points;
    }
    return stream.str();
}

std::uint64_t perft(tempo::core::Board& board, int depth) {
    if (depth == 0) {
        return 1;
    }
    std::uint64_t nodes = 0;
    const std::vector<tempo::core::Move> moves = board.legalMoves();
    for (const tempo::core::Move& move : moves) {
        board.makeMove(move);
        nodes += perft(board, depth - 1);
        board.unmakeMove();
    }
    return nodes;
}

int runPerft(const CliOptions& options, const Output& output) {
    const int depth = intFlag(options, "depth", 1);
    const std::string fen = flagValue(options, "fen");
    auto parsed = fen.empty()
        ? tempo::core::Expected<tempo::core::Board, tempo::core::FenError>(tempo::core::standardRules().initialBoard())
        : tempo::core::Board::fromFen(fen);
    if (!parsed.hasValue()) {
        output.line("error invalid-fen");
        return kExitFatal;
    }

    tempo::core::Board board = parsed.value();
    const auto started = std::chrono::steady_clock::now();
    for (int currentDepth = 1; currentDepth <= depth; ++currentDepth) {
        tempo::core::Board copy = board;
        std::cout << "depth " << currentDepth << ": " << perft(copy, currentDepth) << '\n';
    }
    if (hasFlag(options, "divide")) {
        for (const tempo::core::Move& move : board.legalMoves()) {
            board.makeMove(move);
            const std::uint64_t nodes = perft(board, std::max(0, depth - 1));
            board.unmakeMove();
            std::cout << tempo::core::moveToUci(move, board) << ": " << nodes << '\n';
        }
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - started);
    output.line("perft complete depth=" + std::to_string(depth) + " time_ms=" + std::to_string(elapsed.count()));
    return kExitOk;
}

void collectPositions(
    const tempo::pgn::ImportedVariation& variation,
    tempo::core::Board board,
    int targetPly,
    int* currentPly,
    std::vector<tempo::core::Board>* positions) {
    for (const auto& node : variation.moves) {
        board.makeMove(node.move);
        ++(*currentPly);
        if (targetPly < 0 || *currentPly == targetPly) {
            positions->push_back(board);
        }
    }
}

int runPgn(const CliOptions& options, const Output& output) {
    if (options.positionals.size() < 2U) {
        output.line("error pgn usage: pgn validate|count|extract <file>");
        return kExitFatal;
    }
    std::string error;
    const auto text = readFile(options.positionals[1], &error);
    if (!text.has_value()) {
        output.line("error " + error);
        return kExitFatal;
    }
    const tempo::pgn::PgnFile parsed = tempo::pgn::readFile(*text);
    const std::string action = options.positionals[0];
    // One bad game does not stop the good ones, except when the file is checked
    for (const tempo::pgn::PgnError& pgnError : parsed.problems) {
        const std::string message = "pgn game=" + std::to_string(pgnError.gameIndex) +
            " token=" + std::to_string(pgnError.tokenIndex) + " message=\"" + pgnError.message + "\"";
        if (action == "validate" || parsed.games.empty()) {
            output.line("error " + message);
        } else {
            std::cerr << "warning " << message << '\n';
        }
    }
    if (parsed.games.empty() || (action == "validate" && !parsed.problems.empty())) {
        return kExitFatal;
    }

    if (action == "validate") {
        output.line("pgn valid games=" + std::to_string(parsed.games.size()));
        return kExitOk;
    }
    if (action == "count") {
        std::cout << parsed.games.size() << '\n';
        return kExitOk;
    }
    if (action == "extract") {
        const int targetPly = intFlag(options, "ply", -1);
        const bool epd = flagValue(options, "format", "fen") == "epd";
        for (const auto& game : parsed.games) {
            int currentPly = 0;
            std::vector<tempo::core::Board> positions;
            collectPositions(game.mainline, game.initialBoard, targetPly, &currentPly, &positions);
            for (const tempo::core::Board& board : positions) {
                std::cout << (epd ? tempo::pgn::writeEpd(board) : board.toFen()) << '\n';
            }
        }
        return kExitOk;
    }

    output.line("error unknown pgn action=" + action);
    return kExitFatal;
}

tempo::core::Expected<tempo::tournament::TournamentConfig, std::string> buildTournamentConfig(
    const CliOptions& options,
    bool matchMode,
    bool debug) {
    tempo::tournament::TournamentConfig config;
    const int margin = intFlag(options, "timemargin", 50);
    config.timeControl = parseTimeControl(flagValue(options, "tc", "nodes=1000"), margin);
    config.concurrency = std::max(1, intFlag(options, "concurrency", 1));
    config.seed = uint64Flag(options, "seed", 0);
    config.crashPolicy = hasFlag(options, "recover")
        ? tempo::tournament::CrashPolicy::Recover
        : tempo::tournament::CrashPolicy::LoseOnCrash;
    config.pgnOutputPath = flagValue(options, "pgnout");
    if (hasFlag(options, "resume")) {
        config.statePath = config.pgnOutputPath.empty() ? "tempo-cli.state.json" : config.pgnOutputPath + ".state.json";
    }
    if (hasFlag(options, "openings")) {
        config.openings = parseOpenings(flagValue(options, "openings"));
    }
    if (hasFlag(options, "adjudication")) {
        config.adjudication = parseAdjudication(flagValue(options, "adjudication"));
    }
    if (hasFlag(options, "sprt")) {
        config.sprt = parseSprt(flagValue(options, "sprt"));
        if (config.sprt.enabled) {
            config.gamesPerEncounter = 10000;
        }
    }

    for (const std::string& engineSpec : options.engines) {
        auto parsed = parseEngineSpec(engineSpec, config.timeControl, margin, debug);
        if (!parsed.hasValue()) {
            return parsed.error();
        }
        config.participants.push_back(parsed.value());
    }

    if (matchMode) {
        if (config.participants.size() != 2U) {
            return std::string("match requires exactly two --engine specs");
        }
        config.type = tempo::tournament::TournamentType::RoundRobin;
        if (!config.sprt.enabled) {
            config.gamesPerEncounter = std::max(1, intFlag(options, "games", 1));
        }
        config.rounds = 1;
        return config;
    }

    if (config.participants.size() < 2U) {
        return std::string("tournament requires at least two --engine specs");
    }
    const std::string type = flagValue(options, "type", "round-robin");
    if (type == "gauntlet") {
        config.type = tempo::tournament::TournamentType::Gauntlet;
    } else if (type == "knockout") {
        config.type = tempo::tournament::TournamentType::Knockout;
    } else if (type == "swiss") {
        config.type = tempo::tournament::TournamentType::Swiss;
    } else {
        config.type = tempo::tournament::TournamentType::RoundRobin;
    }
    config.rounds = std::max(1, intFlag(options, "rounds", 1));
    config.gamesPerEncounter = std::max(1, intFlag(options, "games", intFlag(options, "rounds", 2)));
    return config;
}

int runTournamentLike(const CliOptions& options, const Output& output, bool matchMode) {
    auto config = buildTournamentConfig(options, matchMode, hasFlag(options, "debug"));
    if (!config.hasValue()) {
        output.line("error " + config.error());
        return kExitFatal;
    }

    if (!config.value().pgnOutputPath.empty() && !hasFlag(options, "resume")) {
        std::string error;
        if (!writeTextFile(config.value().pgnOutputPath, "", &error)) {
            output.line("error " + error);
            return kExitFatal;
        }
    }

    tempo::tournament::Tournament tournament;
    tempo::tournament::TournamentSnapshot latest;
    TuiState tuiState;
    const tempo::cli::RunType runType = matchMode ? tempo::cli::RunType::Match : tempo::cli::RunType::Tournament;
    std::mutex tuiMutex;
    std::set<int> announcedRunningGames;
    const char* interruptAfterEnv = std::getenv("TEMPO_CLI_INTERRUPT_AFTER_GAMES");
    const int interruptAfterGames =
        interruptAfterEnv == nullptr ? 0 : std::max(0, std::atoi(interruptAfterEnv));
    tournament.gameFinished.connect([&](const tempo::tournament::CompletedGame& game) {
        const std::string line = formatCompletedPlain(game, config.value());
        tempo::cli::RunEvent event;
        event.type = tempo::cli::RunEventType::GameFinished;
        event.snapshot = tempo::cli::fromTournamentSnapshot(tournament.snapshot(), runType, tuiState.started);
        event.completedGame = tempo::cli::fromCompletedGame(game, config.value());
        output.event(event);
        if (output.mode == DisplayMode::Tui) {
            std::lock_guard<std::mutex> lock(tuiMutex);
            tuiState.lastGameLine = line;
            pushTuiLog(&tuiState, line);
        } else if (output.mode == DisplayMode::Plain && output.format == tempo::cli::OutputFormat::Text) {
            output.line(line);
        }
    });
    tournament.updated.connect([&](const tempo::tournament::TournamentSnapshot& snapshot) {
        latest = snapshot;
        if (output.mode == DisplayMode::Tui) {
            std::lock_guard<std::mutex> lock(tuiMutex);
            tuiState.snapshot = snapshot;
            tuiState.hasSnapshot = true;
            tuiState.done = snapshot.finished;
        }
        if (interruptAfterGames > 0 && snapshot.completedGamesCount >= interruptAfterGames &&
            !snapshot.finished) {
            gInterrupted.store(true);
        }
        if (gInterrupted.load()) {
            tournament.stop();
        }
        if (snapshot.scheduledGames == 0) {
            return;
        }
        tempo::cli::RunEvent snapshotEvent;
        snapshotEvent.type = snapshot.finished ? tempo::cli::RunEventType::RunCompleted : tempo::cli::RunEventType::Snapshot;
        snapshotEvent.snapshot = tempo::cli::fromTournamentSnapshot(snapshot, runType, tuiState.started);
        output.event(snapshotEvent);
        for (const auto& running : snapshot.runningGames) {
            if (announcedRunningGames.insert(running.spec.id).second) {
                tempo::cli::RunEvent startedEvent;
                startedEvent.type = tempo::cli::RunEventType::GameStarted;
                startedEvent.snapshot = snapshotEvent.snapshot;
                startedEvent.activeGame = tempo::cli::fromRunningGame(running);
                output.event(startedEvent);
                if (output.mode == DisplayMode::Tui) {
                    std::lock_guard<std::mutex> lock(tuiMutex);
                    pushTuiLog(&tuiState, formatRunningPlain(running));
                } else if (output.mode == DisplayMode::Plain && output.format == tempo::cli::OutputFormat::Text) {
                    output.line(formatRunningPlain(running));
                }
            }
        }
        if (output.mode == DisplayMode::Plain && output.format == tempo::cli::OutputFormat::Text) {
            if (snapshot.finished) {
                return;
            }
            if (snapshot.config.participants.size() == 2U) {
                output.line(renderPlainScoreLine(snapshot));
            } else {
                output.line("progress | games=" + std::to_string(snapshot.completedGamesCount) +
                            "/" + std::to_string(snapshot.scheduledGames));
            }
        } else if (output.mode == DisplayMode::Rich) {
            output.progress(renderRichProgress(snapshot, matchMode));
        }
    });

    tempo::cli::RunSnapshot startingSnapshot;
    startingSnapshot.type = runType;
    startingSnapshot.state = tempo::cli::RunState::Starting;
    startingSnapshot.modeName = matchMode ? "match" : "tournament";
    startingSnapshot.totalGames = config.value().gamesPerEncounter;
    startingSnapshot.engineCount = static_cast<int>(config.value().participants.size());
    startingSnapshot.concurrency = config.value().concurrency;
    startingSnapshot.timeControl = tempo::match::timeControlToPgn(config.value().timeControl);
    output.event({tempo::cli::RunEventType::RunStarted, startingSnapshot, std::nullopt, std::nullopt, {}});

    if (output.mode == DisplayMode::Plain && output.format == tempo::cli::OutputFormat::Text) {
        output.line(std::string("Tempo v0.1 | ") + (matchMode ? "match" : "tournament") +
                    " | engines=" + std::to_string(config.value().participants.size()) +
                    " | tc=" + tempo::match::timeControlToPgn(config.value().timeControl) +
                    " | games=" + std::to_string(config.value().gamesPerEncounter) +
                    " | c=" + std::to_string(config.value().concurrency));
    } else if (output.mode == DisplayMode::Rich && !output.quiet) {
        std::cerr << renderRichBanner(config.value(), matchMode, output.mode) << std::flush;
    }

    if (output.mode == DisplayMode::Tui) {
        std::cerr << "\033[?1049h\033[?25l" << std::flush;
        TerminalRawMode rawMode;
        std::thread worker([&]() {
            tournament.start(config.value());
            std::lock_guard<std::mutex> lock(tuiMutex);
            tuiState.snapshot = tournament.snapshot();
            tuiState.hasSnapshot = true;
            tuiState.done = true;
        });

        bool workerDone = false;
        while (!workerDone) {
            const TuiCommand command = readTuiCommand();
            if (command == TuiCommand::SafeStop) {
                gInterrupted.store(true);
                tournament.stop();
                std::lock_guard<std::mutex> lock(tuiMutex);
                pushTuiLog(&tuiState, "safe stop requested; waiting for running games to finish");
            } else if (command == TuiCommand::Pause) {
                std::lock_guard<std::mutex> lock(tuiMutex);
                tuiState.pauseRequested = true;
                pushTuiLog(&tuiState, "pause requested; runner pause API is not available yet");
            } else if (command == TuiCommand::Resume) {
                std::lock_guard<std::mutex> lock(tuiMutex);
                tuiState.pauseRequested = false;
                pushTuiLog(&tuiState, "resume requested");
            } else if (command == TuiCommand::Down) {
                std::lock_guard<std::mutex> lock(tuiMutex);
                const int maxIndex = std::max(0, static_cast<int>(tuiState.snapshot.runningGames.size()) - 1);
                tuiState.selectedGame = std::min(maxIndex, tuiState.selectedGame + 1);
            } else if (command == TuiCommand::Up) {
                std::lock_guard<std::mutex> lock(tuiMutex);
                tuiState.selectedGame = std::max(0, tuiState.selectedGame - 1);
            } else if (command == TuiCommand::Details) {
                std::lock_guard<std::mutex> lock(tuiMutex);
                tuiState.showDetails = !tuiState.showDetails;
            } else if (command == TuiCommand::Log) {
                std::lock_guard<std::mutex> lock(tuiMutex);
                tuiState.showLog = !tuiState.showLog;
            } else if (command == TuiCommand::Help) {
                std::lock_guard<std::mutex> lock(tuiMutex);
                tuiState.showHelp = !tuiState.showHelp;
            } else if (command == TuiCommand::CloseOverlay) {
                std::lock_guard<std::mutex> lock(tuiMutex);
                tuiState.showHelp = false;
                tuiState.showLog = false;
                tuiState.showDetails = false;
            }
            TuiState copy;
            {
                std::lock_guard<std::mutex> lock(tuiMutex);
                copy = tuiState;
                workerDone = tuiState.done;
            }
            std::cerr << renderTuiDashboard(copy, matchMode) << std::flush;
            if (!workerDone) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }
        if (worker.joinable()) {
            worker.join();
        }
        {
            std::lock_guard<std::mutex> lock(tuiMutex);
            std::cerr << renderTuiDashboard(tuiState, matchMode) << std::flush;
        }
        std::cerr << "\033[?25h\033[?1049l" << std::flush;
    } else {
        tournament.start(config.value());
        output.finishProgress();
    }
    latest = tournament.snapshot();

    if (gInterrupted.load()) {
        output.line("interrupted");
        return kExitInterrupted;
    }
    if (!latest.statusMessage.empty() && output.mode == DisplayMode::Plain &&
        output.format == tempo::cli::OutputFormat::Text) {
        output.line("status \"" + latest.statusMessage + "\"");
    }

    if (output.mode == DisplayMode::Rich && !output.quiet) {
        std::cerr << renderRichFinal(latest, matchMode, output.mode) << std::flush;
    } else if (output.mode == DisplayMode::Tui) {
        output.line("final | games=" + std::to_string(latest.completedGamesCount) +
                    "/" + std::to_string(latest.scheduledGames));
    } else if (output.format == tempo::cli::OutputFormat::Text) {
        if (latest.config.participants.size() == 2U) {
            std::ostringstream finalLine;
            finalLine << "final | +" << latest.matchStatistics.wins
                      << " -" << latest.matchStatistics.losses
                      << " =" << latest.matchStatistics.draws
                      << " | elo=" << std::fixed << std::setprecision(1)
                      << latest.matchStatistics.eloDifference
                      << " | games=" << latest.completedGamesCount
                      << "/" << latest.scheduledGames;
            output.line(finalLine.str());
            if (latest.sprt.enabled) {
                output.line("sprt | " + formatSprt(latest.sprt));
            }
        } else {
            output.line("final | games=" + std::to_string(latest.completedGamesCount) +
                        "/" + std::to_string(latest.scheduledGames));
            output.line(formatStandingsLine(latest.standings));
        }
        if (!latest.config.pgnOutputPath.empty()) {
            output.line("pgn written to " + latest.config.pgnOutputPath);
        }
    }
    if (!latest.statusMessage.empty() &&
        latest.completedGames.empty() &&
        latest.statusMessage.find("complete") == std::string::npos) {
        return kExitFatal;
    }
    if (latest.sprt.enabled && latest.sprt.decision == tempo::tournament::SprtDecision::AcceptH1) {
        return kExitSprtH1;
    }
    if (latest.sprt.enabled && latest.sprt.decision == tempo::tournament::SprtDecision::AcceptH0) {
        return kExitSprtH0;
    }
    return kExitOk;
}

void printHelp(const std::string& command = {}) {
    if (command == "match") {
        std::cout
            << "tempo-cli match --engine <spec> --engine <spec> [options]\n\n"
            << "Summary:\n"
            << "  Run a two-engine match with optional SPRT and PGN output.\n\n"
            << "Required:\n"
            << "  --engine cmd=<path> [name=<label>] [proto=uci|xboard]   repeat exactly twice\n\n"
            << "Match options:\n"
            << "  --games <n>  --tc <spec>  --concurrency <n>  --seed <n>\n"
            << "  --openings file=<path> [format=epd|pgn] [plies=<n>]\n"
            << "  --sprt elo0=<n> elo1=<n> alpha=<f> beta=<f>\n"
            << "  --pgnout <file>  --recover  --resume\n\n"
            << "Output:\n"
            << "  --format text|jsonl  --color auto|always|never  --no-color  --tui\n\n"
            << "Example:\n"
            << "  tempo-cli match --engine cmd=./new name=New --engine cmd=./base name=Base \\\n"
            << "    --tc nodes=1000 --games 20 --seed 42 --pgnout match.pgn --format jsonl\n";
        return;
    }
    if (command == "tournament") {
        std::cout
            << "tempo-cli tournament --engine <spec> --engine <spec> [options]\n\n"
            << "Summary:\n"
            << "  Run a multi-engine round-robin, gauntlet, knockout, or swiss event.\n\n"
            << "Required:\n"
            << "  --engine cmd=<path> [name=<label>]   repeat two or more times\n\n"
            << "Tournament options:\n"
            << "  --type round-robin|gauntlet|knockout|swiss  --rounds <n>  --games <n>\n"
            << "  --tc <spec>  --concurrency <n>  --seed <n>  --pgnout <file>\n\n"
            << "Output:\n"
            << "  --format text|jsonl  --color auto|always|never  --no-color  --tui\n\n"
            << "Example:\n"
            << "  tempo-cli tournament --type round-robin --engine cmd=./a --engine cmd=./b \\\n"
            << "    --rounds 2 --tc 60+0.6 --concurrency 2 --tui\n";
        return;
    }
    if (command == "perft") {
        std::cout
            << "tempo-cli perft [--fen <fen>] [--depth <n>] [--divide]\n\n"
            << "Example:\n"
            << "  tempo-cli perft --depth 5\n";
        return;
    }
    if (command == "pgn") {
        std::cout
            << "tempo-cli pgn validate|count|extract <file> [options]\n\n"
            << "Options:\n"
            << "  --ply <n>  --format fen|epd\n\n"
            << "Example:\n"
            << "  tempo-cli pgn validate games.pgn\n";
        return;
    }
    std::cout
        << "tempo-cli <subcommand> [options]\n"
        << "\n"
        << "subcommands:\n"
        << "  match       run a two-engine match\n"
        << "  tournament  run a multi-engine tournament\n"
        << "  perft       run core perft\n"
        << "  pgn         validate, count, or extract PGN positions\n"
        << "\n"
        << "global flags:\n"
        << "  --format text|jsonl  --color auto|always|never  --no-color  --tui\n"
        << "  --quiet  --debug  --seed <n>  --help  --version\n"
        << "\n"
        << "examples:\n"
        << "  tempo-cli match --engine cmd=./a --engine cmd=./b --tc nodes=1000 --games 2\n"
        << "  tempo-cli tournament --engine cmd=./a --engine cmd=./b --type round-robin --tui\n"
        << "  tempo-cli perft --depth 5\n";
}

DisplayMode outputMode(const CliOptions& options) {
    if (hasFlag(options, "tui")) {
        if (!stderrIsTty()) {
            return DisplayMode::Plain;
        }
        return DisplayMode::Tui;
    }
    if (!colorEnabled(options) || !stderrIsTty() || outputFormat(options) == tempo::cli::OutputFormat::JsonLines) {
        return DisplayMode::Plain;
    }
    return DisplayMode::Rich;
}

Output makeOutput(const CliOptions& options) {
    Output output;
    output.mode = outputMode(options);
    output.format = outputFormat(options);
    output.quiet = hasFlag(options, "quiet");
    output.color = colorEnabled(options);
    if (hasFlag(options, "tui") && output.mode != DisplayMode::Tui && !output.quiet) {
        output.line("warning --tui requested but stderr is not a TTY; falling back to plain output");
    }
    return output;
}

}  // namespace

int main(int argc, char** argv) {
    std::signal(SIGINT, handleSignal);
    const CliOptions options = parseCommandLine(argc, argv);
    if (options.command.empty() || options.command == "--help" || options.command == "-h" ||
        hasFlag(options, "help")) {
        printHelp(options.command == "--help" || options.command == "-h" ? std::string() : options.command);
        return kExitOk;
    }
    if (options.command == "--version" || options.command == "-v" || hasFlag(options, "version")) {
        std::cout << "tempo-cli 0.1.0\n";
        return kExitOk;
    }

    const Output output = makeOutput(options);
    if (const auto validationError = validateGlobalOptions(options); validationError.has_value()) {
        output.line("error " + *validationError);
        return kExitFatal;
    }
    try {
        if (options.command == "perft") {
            return runPerft(options, output);
        }
        if (options.command == "pgn") {
            return runPgn(options, output);
        }
        if (options.command == "match") {
            return runTournamentLike(options, output, true);
        }
        if (options.command == "tournament") {
            return runTournamentLike(options, output, false);
        }
        output.line("error unknown command=" + options.command);
        return kExitFatal;
    } catch (const std::exception& exception) {
        output.line(std::string("error exception=\"") + exception.what() + "\"");
        return kExitFatal;
    }
}
