#include "tui/engine_session.hpp"

#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <utility>

#include "engine/uci.hpp"

namespace tempo::tui {
namespace {

using tempo::engine::EngineDefinition;
using tempo::engine::EngineError;
using tempo::engine::SearchInfo;
using tempo::engine::UciEngine;

constexpr const char* kChess960Option = "UCI_Chess960";

}  // namespace

EngineSession::EngineSession() {
    if (pipe(pipe_) != 0) {
        throw std::runtime_error("can't make a pipe");
    }
    for (const int fd : pipe_) {
        fcntl(fd, F_SETFL, O_NONBLOCK);
        fcntl(fd, F_SETFD, FD_CLOEXEC);
    }
    thread_ = std::thread([this] { work(); });
}

EngineSession::~EngineSession() {
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        quitting_ = true;
        ++current_;
    }
    wake_.notify_one();
    thread_.join();
    close(pipe_[0]);
    close(pipe_[1]);
}

void EngineSession::setEngine(EngineDefinition definition) {
    const std::lock_guard<std::mutex> lock(mutex_);
    definition_ = std::move(definition);
    request_.reset();
    news_ = News();
    ++current_;
}

void EngineSession::newGame() {
    const std::lock_guard<std::mutex> lock(mutex_);
    newGame_ = true;
}

void EngineSession::search(
    const tempo::core::Board& board,
    std::vector<tempo::core::Move> history,
    tempo::engine::SearchLimits limits) {
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        news_ = News();
        request_ = Request{board, std::move(history), std::move(limits), ++current_};
    }
    wake_.notify_one();
}

void EngineSession::cancel() {
    const std::lock_guard<std::mutex> lock(mutex_);
    news_ = News();
    request_.reset();
    ++current_;
}

EngineSession::News EngineSession::takeNews() {
    char bytes[64];
    while (read(pipe_[0], bytes, sizeof(bytes)) > 0) {
    }
    const std::lock_guard<std::mutex> lock(mutex_);
    return std::exchange(news_, News());
}

template <typename Change>
void EngineSession::report(std::uint64_t number, Change change) {
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (number != current_) {
            return;
        }
        change(news_);
    }
    const char byte = 'n';
    if (write(pipe_[1], &byte, 1) < 0) {
        // a full pipe already wakes the reader up
    }
}

void EngineSession::work() {
    std::optional<EngineDefinition> definition;
    std::unique_ptr<UciEngine> engine;
    bool chess960 = false;
    std::uint64_t number = 0;

    while (true) {
        std::optional<Request> request;
        bool startNewGame = false;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock, [this] { return quitting_ || request_.has_value(); });
            if (quitting_) {
                break;
            }
            request = std::exchange(request_, std::nullopt);
            startNewGame = std::exchange(newGame_, false);
            if (definition_.has_value()) {
                definition = std::exchange(definition_, std::nullopt);
                engine.reset();
            }
        }
        number = request->number;
        if (!definition.has_value()) {
            report(number, [](News& news) { news.problem = "No chess engine is chosen yet."; });
            continue;
        }

        bool failed = false;
        if (engine == nullptr) {
            engine = std::make_unique<UciEngine>(*definition);
            engine->errorOccurred.connect([&](const EngineError& error) {
                failed = true;
                report(number, [&](News& news) { news.problem = error.message; });
            });
            engine->infoReceived.connect([&](const SearchInfo& info) {
                // engines also send lines that only name the move they look at, and further variations
                if (!info.depth.has_value() || !info.score.has_value() || info.multiPv.value_or(1) != 1) {
                    return;
                }
                report(number, [&](News& news) { news.info = info; });
            });
            engine->bestMoveReceived.connect([&](const tempo::engine::BestMove& best) {
                report(number, [&](News& news) { news.bestMove = best.move; });
            });
            engine->start();
            if (!failed) {
                for (const auto& [name, value] : definition->storedOptionValues) {
                    engine->setOption(name, value);
                }
            }
            chess960 = false;
            startNewGame = true;
        }
        if (!failed && startNewGame) {
            engine->newGame();
        }
        if (!failed && request->board.isChess960() != chess960) {
            const auto& options = engine->advertisedOptions();
            if (std::any_of(options.begin(), options.end(), [](const auto& option) {
                    return option.name == kChess960Option;
                })) {
                chess960 = request->board.isChess960();
                engine->setOption(kChess960Option, chess960 ? "true" : "false");
            }
        }
        if (!failed) {
            request->limits.stopRequested = [this, wanted = number] {
                const std::lock_guard<std::mutex> lock(mutex_);
                return wanted != current_;
            };
            engine->setPosition(request->board, request->history);
            engine->go(request->limits);
        }
        if (failed) {
            engine.reset();
        }
    }
    if (engine != nullptr) {
        engine->quit();
    }
}

}  // namespace tempo::tui
