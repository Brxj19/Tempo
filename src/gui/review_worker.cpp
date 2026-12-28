#include "gui/review_worker.hpp"

#include "gui/board/eval_bar.hpp"
#include "gui/engine_support.hpp"

namespace tempo::gui {
namespace {

constexpr int kMoveTimeMs = 250;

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
    engine->errorOccurred.connect([&](const tempo::engine::EngineError& error) {
        problem = QString::fromStdString(error.message);
    });
    engine->infoReceived.connect([&](const tempo::engine::SearchInfo& info) {
        // Scores of positions that are still between two bounds come without moves.
        if (info.multiPv.value_or(1) == 1 && info.score.has_value() && !info.pv.empty()) {
            newest = info;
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
    engine->newGame();

    tempo::engine::SearchLimits limits;
    limits.moveTimeMs = kMoveTimeMs;
    limits.stopRequested = stopped;
    const std::vector<tempo::core::Board>& boards = request.review.boards();
    const std::vector<tempo::core::Move>& moves = request.review.moves();
    // From the end to the start, so that the engine remembers what a move leads to when it judges it.
    for (int ply = static_cast<int>(moves.size()); ply >= 0; --ply) {
        const tempo::core::Board& board = boards[static_cast<std::size_t>(ply)];
        ReviewedPosition position;
        if (const auto ending = scoreOfEnding(board); ending.has_value()) {
            position.scoreForWhite = *ending;
        } else {
            std::vector<tempo::core::Move> history = request.startHistory;
            history.insert(history.end(), moves.begin(), moves.begin() + ply);
            newest.reset();
            if (request.engine.protocol == tempo::engine::EngineProtocol::Uci) {
                engine->setOption("UCI_Chess960", board.isChess960() ? "true" : "false");
            }
            engine->setPosition(board, history);
            engine->go(limits);
            if (stopped() || !working()) {
                break;
            }
            if (!newest.has_value()) {
                emit failed(request.id, QStringLiteral("The engine gives no scores, so it can't review a game"));
                break;
            }
            position.scoreForWhite = whiteScore(*newest->score, board.sideToMove());
            position.bestLine = newest->pv;
        }
        emit positionReviewed(request.id, ply, position);
    }
    engine->quit();
}

}  // namespace tempo::gui
