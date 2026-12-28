#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include <QString>

#include "gui/game_review.hpp"

namespace tempo::gui {

/// Goes through the mistakes of one side in a reviewed game. The player looks for a better move for each.
class Practice {
public:
    enum class Step : std::uint8_t {
        Asking,
        /// An engine looks at the move that the player tried.
        Checking,
        Solved,
        AnswerShown
    };

    Practice(const GameReview& review, tempo::core::Color side);

    /// The mistakes and blunders of this side, as the number of moves up to and with each of them.
    [[nodiscard]] static std::vector<int> mistakes(const GameReview& review, tempo::core::Color side);

    [[nodiscard]] tempo::core::Color side() const;
    [[nodiscard]] Step step() const;
    /// The number of moves before the mistake.
    [[nodiscard]] int ply() const;
    [[nodiscard]] tempo::core::Move badMove() const;
    [[nodiscard]] tempo::core::Move bestMove() const;
    /// The position to show: the one before the mistake, or after the move that the player tried.
    [[nodiscard]] tempo::core::Board board() const;
    [[nodiscard]] std::optional<tempo::core::Move> triedMove() const;
    [[nodiscard]] bool hasNext() const;

    /// Answers at once when it can. Otherwise the step is Checking and judge() has to follow.
    void tryMove(const tempo::core::Move& move);
    void judge(const tempo::engine::SearchScore& scoreForWhite);
    void giveHint();
    void showAnswer();
    void next();

    /// "Mistake 1 of 3"
    [[nodiscard]] QString title() const;
    [[nodiscard]] QString text() const;

private:
    [[nodiscard]] QString san(const tempo::core::Move& move) const;
    [[nodiscard]] QString question() const;

    GameReview review_;
    tempo::core::Color side_;
    std::vector<int> mistakes_;
    std::size_t index_ = 0;
    int solved_ = 0;
    Step step_ = Step::Asking;
    std::optional<tempo::core::Move> tried_;
    QString remark_;
};

}  // namespace tempo::gui
