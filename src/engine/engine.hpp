#pragma once

#include <cstdint>
#include <memory>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include <QByteArray>
#include <QProcess>

#include "core/board.hpp"
#include "core/move.hpp"
#include "engine/option.hpp"

namespace tempo::engine {

template <typename T>
class Signal {
public:
    using Callback = std::function<void(const T&)>;

    std::size_t connect(Callback callback) {
        slots_.push_back({nextId_, std::move(callback)});
        return nextId_++;
    }

    void notify(const T& value) const {
        for (const auto& slot : slots_) {
            slot.callback(value);
        }
    }

    void clear() {
        slots_.clear();
    }

private:
    struct Slot {
        std::size_t id;
        Callback callback;
    };

    std::vector<Slot> slots_;
    std::size_t nextId_ = 1;
};

enum class SearchScoreKind {
    Centipawns,
    Mate
};

struct SearchScore {
    SearchScoreKind kind = SearchScoreKind::Centipawns;
    int value = 0;
};

struct SearchInfo {
    std::optional<int> multiPv;
    std::optional<int> depth;
    std::optional<int> seldepth;
    std::optional<SearchScore> score;
    std::optional<std::uint64_t> nodes;
    std::optional<std::uint64_t> nps;
    std::optional<std::uint64_t> timeMs;
    std::optional<int> hashfull;
    std::vector<tempo::core::Move> pv;
};

struct BestMove {
    tempo::core::Move move;
    std::optional<tempo::core::Move> ponder;
};

struct SearchLimits {
    std::optional<int> whiteTimeMs;
    std::optional<int> blackTimeMs;
    std::optional<int> whiteIncrementMs;
    std::optional<int> blackIncrementMs;
    std::optional<int> movesToGo;
    std::optional<int> moveTimeMs;
    std::optional<int> depth;
    std::optional<std::uint64_t> nodes;
    bool infinite = false;
    bool ponder = false;
    // Asked again and again during a search; once it answers true, the engine is told to stop
    std::function<bool()> stopRequested;
};

enum class EngineErrorCode {
    LaunchFailed,
    HandshakeTimeout,
    ReadyTimeout,
    SearchTimeout,
    Crashed,
    InvalidMove,
    ParseError,
    UnsupportedOption,
    Resigned
};

struct EngineError {
    EngineErrorCode code = EngineErrorCode::ParseError;
    std::string engineName;
    std::string message;
    std::string transcriptPath;
};

class Engine {
public:
    virtual ~Engine() = default;

    virtual void start() = 0;
    virtual void quit() = 0;
    virtual void newGame() = 0;
    virtual void setOption(std::string name, std::string value) = 0;
    virtual void setPosition(const tempo::core::Board& board, const std::vector<tempo::core::Move>& history) = 0;
    virtual void go(const SearchLimits& limits) = 0;
    virtual void stop() = 0;
    [[nodiscard]] virtual bool isRunning() const = 0;
    [[nodiscard]] virtual const EngineDefinition& definition() const = 0;
    [[nodiscard]] virtual const std::vector<EngineOption>& advertisedOptions() const = 0;

    Signal<SearchInfo> infoReceived;
    Signal<BestMove> bestMoveReceived;
    Signal<EngineError> errorOccurred;
    Signal<std::string> transcriptLineReceived;
};

class TranscriptLogger;

class ProcessEngineBase : public Engine {
public:
    explicit ProcessEngineBase(EngineDefinition definition);
    ~ProcessEngineBase() override;

    [[nodiscard]] bool isRunning() const override;
    [[nodiscard]] const EngineDefinition& definition() const override;
    [[nodiscard]] const std::vector<EngineOption>& advertisedOptions() const override;
    void quit() override;

protected:
    class EngineFailure : public std::runtime_error {
    public:
        explicit EngineFailure(EngineError error);
        [[nodiscard]] const EngineError& error() const;

    private:
        EngineError error_;
    };

    void startProcess();
    void sendLine(const std::string& line);
    [[nodiscard]] std::string readLineOrThrow(int timeoutMs, EngineErrorCode timeoutCode, const std::string& timeoutMessage,
                                              const std::function<void()>& whileWaiting = {});
    /// The next line, or nothing when none comes in that time.
    [[nodiscard]] std::optional<std::string> readLineWithin(int timeoutMs);
    [[nodiscard]] bool tryReadLine(std::string& line);
    void storePositionContext(const tempo::core::Board& board, const std::vector<tempo::core::Move>& history);
    [[nodiscard]] const tempo::core::Board& currentBoard() const;
    [[nodiscard]] const std::vector<tempo::core::Move>& currentHistory() const;
    void updateCurrentBoard(const tempo::core::Board& board);
    void setAdvertisedOptions(std::vector<EngineOption> options);
    void setDetectedName(std::string name);
    void setDetectedAuthor(std::string author);
    void fail(EngineErrorCode code, const std::string& message) const;
    void emitError(const EngineError& error) const;
    [[nodiscard]] std::string transcriptPath() const;
    [[nodiscard]] const TimeoutPolicy& timeouts() const;
    QProcess& process();

private:
    void flushStandardError();
    void forceKillIfRunning();

    EngineDefinition definition_;
    std::vector<EngineOption> advertisedOptions_;
    QProcess process_;
    std::unique_ptr<TranscriptLogger> transcriptLogger_;
    std::optional<tempo::core::Board> currentBoard_;
    std::vector<tempo::core::Move> currentHistory_;
    QByteArray stdoutBuffer_;
    QByteArray stderrBuffer_;
};

}  // namespace tempo::engine
