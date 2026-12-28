#include "gui/review_worker.hpp"

#include "gui/board/eval_bar.hpp"
#include "gui/engine_support.hpp"

namespace tempo::gui {
namespace {

/// The result of a game that is over, so that no engine has to be asked.
std::optional<tempo::engine::SearchScore> scoreOfEnding(const tempo::core::Board& board) {
    using tempo::core::GameResult;
    using tempo::engine::SearchScore;
    using tempo::engine::SearchScoreKind;
    switch (board.result()) {
    case GameResult::Ongoing: return std::nullopt;
    case GameResult::WhiteWinsCheckmate: return SearchScore{SearchScoreKind::Mate, 1};
    case GameResult::BlackWinsCheckmate: return SearchScore{SearchScoreKind::Mate, -1};
    default: return SearchScore{};
    }
}

}  // namespace

ReviewWorker::ReviewWorker(QObject* parent) : QObject(parent) {}

quint64 ReviewWorker::beginNext() {
    return ++newestId_;
}

void ReviewWorker::review(const tempo::gui::ReviewRequest& request) {
    const auto stopped = [&] { return request.id != newestId_; };
    if (stopped()) {
        return;
    }
    const std::unique_ptr<tempo::engine::Engine> engine = createEngineInstance(request.engine);
    QString problem;
    std::optional<tempo::engine::SearchInfo> newest;
    std::optional<tempo::engine::SearchInfo> second;
    engine->errorOccurred.connect([&](const tempo::engine::EngineError& error) {
        problem = QString::fromStdString(error.message);
    });
    engine->infoReceived.connect([&](const tempo::engine::SearchInfo& info) {
        // Scores of positions that are still between two bounds come without moves.
        if (info.score.has_value() && !info.pv.empty()) {
            const int line = info.multiPv.value_or(1);
            (line == 1 ? newest : second) = info;
        }
    });
    const auto working = [&] {
        if (!problem.isEmpty() || !engine->isRunning()) {
            emit failed(request.id, problem.isEmpty() ? QStringLiteral("The engine stopped") : problem);
            return false;
        }
        return true;
    };

    engine->start();
    if (!working()) {
        return;
    }
    for (const auto& [name, value] : request.engine.storedOptionValues) {
        if (name != "MultiPV") {
            engine->setOption(name, value);
        }
    }
    if (request.engine.protocol == tempo::engine::EngineProtocol::Uci && !request.review.boards().empty()) {
        // The second line tells whether the best move was the only good one.
        engine->setOption("MultiPV", "2");
    }
    engine->newGame();

    tempo::engine::SearchLimits limits;
    limits.nodes = static_cast<std::uint64_t>(request.nodes);
    limits.moveTimeMs = request.moveTimeMs;
    limits.stopRequested = stopped;
    const std::vector<tempo::core::Board>& boards = request.review.boards();
    const std::vector<tempo::core::Move>& moves = request.review.moves();
    const auto look = [&](const tempo::core::Board& board, const std::vector<tempo::core::Move>& played)
        -> std::optional<ReviewedPosition> {
        ReviewedPosition position;
        if (const auto ending = scoreOfEnding(board); ending.has_value()) {
            position.scoreForWhite = *ending;
            return position;
        }
        std::vector<tempo::core::Move> history = request.startHistory;
        history.insert(history.end(), played.begin(), played.end());
        newest.reset();
        second.reset();
        if (request.engine.protocol == tempo::engine::EngineProtocol::Uci) {
            engine->setOption("UCI_Chess960", board.isChess960() ? "true" : "false");
        }
        engine->setPosition(board, history);
        engine->go(limits);
        if (stopped() || !working()) {
            return std::nullopt;
        }
        if (!newest.has_value()) {
            emit failed(request.id, QStringLiteral("The engine gives no scores, so it can't review a game"));
            return std::nullopt;
        }
        position.scoreForWhite = whiteScore(*newest->score, board.sideToMove());
        position.bestLine = newest->pv;
        if (second.has_value() && !(second->pv.front() == newest->pv.front())) {
            position.secondForWhite = whiteScore(*second->score, board.sideToMove());
        }
        return position;
    };

    bool finished = true;
    // From the end to the start, so that the engine remembers what a move leads to when it judges it.
    for (int ply = static_cast<int>(boards.size()) - 1; ply >= 0 && finished; --ply) {
        const auto position = look(boards[static_cast<std::size_t>(ply)], {moves.begin(), moves.begin() + ply});
        finished = position.has_value();
        if (finished) {
            emit positionReviewed(request.id, ply, *position);
        }
    }
    for (std::size_t index = 0; index < request.variations.size() && finished; ++index) {
        const VariationToReview& variation = request.variations[index];
        const auto position = look(variation.board, variation.moves);
        finished = position.has_value();
        if (finished) {
            emit variationReviewed(request.id, variation.node, *position);
        }
    }
    engine->quit();
}

}  // namespace tempo::gui
