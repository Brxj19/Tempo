// Runs a UCI engine on a thread of its own, because a search blocks until its best move is there.
// The screen asks for searches and collects the news; a new search replaces the one before.
#pragma once

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "core/board.hpp"
#include "engine/engine.hpp"

namespace tempo::tui {

class EngineSession {
public:
    // What happened since the last look, all about the newest search
    struct News {
        std::optional<tempo::engine::SearchInfo> info;  // only the latest one, always with a depth and a score
        std::optional<tempo::core::Move> bestMove;
        std::string problem;  // the engine stopped; the next search starts it again
    };

    EngineSession();
    ~EngineSession();
    EngineSession(const EngineSession&) = delete;
    EngineSession& operator=(const EngineSession&) = delete;

    void setEngine(tempo::engine::EngineDefinition definition);  // started by the next search
    void newGame();
    void search(
        const tempo::core::Board& board,
        std::vector<tempo::core::Move> history,
        tempo::engine::SearchLimits limits);
    void cancel();  // nothing more is reported about the current search

    [[nodiscard]] int newsFd() const { return pipe_[0]; }  // readable when there is news
    [[nodiscard]] News takeNews();

private:
    struct Request {
        tempo::core::Board board;
        std::vector<tempo::core::Move> history;
        tempo::engine::SearchLimits limits;
        std::uint64_t number = 0;
    };

    void work();
    template <typename Change>
    void report(std::uint64_t number, Change change);

    std::mutex mutex_;
    std::condition_variable wake_;
    // guarded by mutex_
    std::optional<tempo::engine::EngineDefinition> definition_;  // set when the engine has to be (re)started
    std::optional<Request> request_;
    std::uint64_t current_ = 0;  // number of the search that is wanted now
    bool newGame_ = false;
    bool quitting_ = false;
    News news_;

    int pipe_[2] = {-1, -1};
    std::thread thread_;
};

}  // namespace tempo::tui
