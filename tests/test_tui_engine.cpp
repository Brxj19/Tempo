#include <gtest/gtest.h>
#include <poll.h>

#include <chrono>
#include <string>

#include "core/notation.hpp"
#include "core/variant.hpp"
#include "engine/uci.hpp"
#include "tui/engine_session.hpp"

namespace {

using tempo::core::Board;
using tempo::engine::EngineDefinition;
using tempo::engine::SearchLimits;
using tempo::tui::EngineSession;

const Board& startBoard() {
    static const Board board = tempo::core::standardRules().initialBoard();
    return board;
}

EngineDefinition mockEngine(const std::string& mode) {
    EngineDefinition definition;
    definition.name = "Mock";
    definition.executablePath = std::string(TEMPO_TEST_BINARY_DIR) + "/tempo_mock_engine";
    definition.arguments = {"uci", mode};
    definition.timeoutPolicy.readyMs = 500;
    return definition;
}

SearchLimits infinite() {
    SearchLimits limits;
    limits.infinite = true;
    return limits;
}

SearchLimits depth(int value) {
    SearchLimits limits;
    limits.depth = value;
    return limits;
}

// Collects news until there is some that ends the wait
template <typename Done>
EngineSession::News waitForNews(EngineSession& session, Done done) {
    EngineSession::News all;
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < end && !done(all)) {
        pollfd ready = {session.newsFd(), POLLIN, 0};
        if (poll(&ready, 1, 100) <= 0) {
            continue;
        }
        EngineSession::News news = session.takeNews();
        if (news.info.has_value()) {
            all.info = news.info;
        }
        if (news.bestMove.has_value()) {
            all.bestMove = news.bestMove;
        }
        if (!news.problem.empty()) {
            all.problem = news.problem;
        }
    }
    return all;
}

bool finished(const EngineSession::News& news) {
    return news.bestMove.has_value() || !news.problem.empty();
}

// REQ-ENG-01, REQ-ENG-03
TEST(UciStop, EndsAnInfiniteSearch) {
    tempo::engine::UciEngine engine(mockEngine("interactive"));
    std::string problem;
    int best = 0;
    engine.errorOccurred.connect([&](const tempo::engine::EngineError& error) { problem = error.message; });
    engine.bestMoveReceived.connect([&](const tempo::engine::BestMove&) { ++best; });
    engine.start();
    engine.setPosition(startBoard(), {});
    SearchLimits limits = infinite();
    int asked = 0;
    limits.stopRequested = [&] { return ++asked > 3; };
    engine.go(limits);
    EXPECT_EQ(problem, "");
    EXPECT_EQ(best, 1);
    EXPECT_TRUE(engine.isRunning());
    engine.quit();
}

TEST(UciStop, GivesUpOnAnEngineThatIgnoresIt) {
    tempo::engine::UciEngine engine(mockEngine("ignore_stop"));
    std::optional<tempo::engine::EngineErrorCode> code;
    engine.errorOccurred.connect([&](const tempo::engine::EngineError& error) { code = error.code; });
    engine.start();
    engine.setPosition(startBoard(), {});
    SearchLimits limits = infinite();
    limits.stopRequested = [] { return true; };
    engine.go(limits);
    EXPECT_EQ(code, tempo::engine::EngineErrorCode::SearchTimeout);
    EXPECT_FALSE(engine.isRunning());
}

TEST(TuiEngineSession, ReportsScoreAndBestMove) {
    EngineSession session;
    session.setEngine(mockEngine("interactive"));
    session.search(startBoard(), {}, depth(3));
    const auto news = waitForNews(session, finished);
    ASSERT_TRUE(news.info.has_value());
    EXPECT_EQ(news.info->depth, 3);  // the line that only names the current move is left out
    ASSERT_TRUE(news.bestMove.has_value());
    EXPECT_EQ(tempo::core::moveToUci(*news.bestMove, startBoard()), "a2a3");
}

TEST(TuiEngineSession, ANewSearchReplacesTheOneBefore) {
    EngineSession session;
    session.setEngine(mockEngine("interactive"));
    session.search(startBoard(), {}, infinite());
    waitForNews(session, [](const auto& news) { return news.info.has_value(); });

    const auto e4 = tempo::core::moveFromUci("e2e4", startBoard()).value();
    const Board afterE4 = startBoard().afterMove(e4);
    session.search(afterE4, {e4}, depth(3));
    const auto news = waitForNews(session, finished);
    ASSERT_TRUE(news.bestMove.has_value());  // the answer to the first search is not reported
    EXPECT_EQ(tempo::core::moveToUci(*news.bestMove, afterE4), "a7a5");
}

TEST(TuiEngineSession, IsSilentAfterCancel) {
    EngineSession session;
    session.setEngine(mockEngine("interactive"));
    session.search(startBoard(), {}, infinite());
    waitForNews(session, [](const auto& news) { return news.info.has_value(); });
    session.cancel();
    static_cast<void>(session.takeNews());
    pollfd ready = {session.newsFd(), POLLIN, 0};
    EXPECT_EQ(poll(&ready, 1, 300), 0);
}

TEST(TuiEngineSession, StartsAgainAfterACrash) {
    EngineSession session;
    session.setEngine(mockEngine("crash_after_go"));
    for (int attempt = 0; attempt < 2; ++attempt) {
        session.search(startBoard(), {}, depth(3));
        EXPECT_NE(waitForNews(session, finished).problem.find("exited unexpectedly"), std::string::npos);
    }
    session.setEngine(mockEngine("interactive"));
    session.search(startBoard(), {}, depth(3));
    EXPECT_TRUE(waitForNews(session, finished).bestMove.has_value());
}

TEST(TuiEngineSession, NeedsAnEngine) {
    EngineSession session;
    session.search(startBoard(), {}, depth(3));
    EXPECT_FALSE(waitForNews(session, finished).problem.empty());

    EngineDefinition missing = mockEngine("interactive");
    missing.executablePath = "/nowhere/engine";
    session.setEngine(missing);
    session.search(startBoard(), {}, depth(3));
    EXPECT_FALSE(waitForNews(session, finished).problem.empty());
}

}  // namespace
