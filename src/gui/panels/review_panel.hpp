#pragma once

#include <array>

#include <QWidget>

#include "gui/game_review.hpp"

class QFrame;
class QGridLayout;
class QLabel;
class QPushButton;
class QToolButton;

namespace tempo::gui {

class EvalGraph;

/// How far a review is.
struct ReviewProgress {
    bool running = false;
    int done = 0;
    int total = 0;
};

/// The button that asks for a review, or how far it is and a button that stops it.
class ReviewStarter : public QWidget {
    Q_OBJECT

public:
    explicit ReviewStarter(QWidget* parent = nullptr);
    void setProgress(const ReviewProgress& progress, bool offer);

signals:
    void reviewRequested();
    void reviewStopped();

private:
    QPushButton* start_ = nullptr;
    QLabel* label_ = nullptr;
    QPushButton* stop_ = nullptr;
};

/// How both sides played: a graph, the accuracy and the number of moves with each rating.
class ReviewPanel : public QWidget {
    Q_OBJECT

public:
    explicit ReviewPanel(QWidget* parent = nullptr);

    void setReview(const GameReview& review, const ReviewProgress& progress, bool offer);
    void setPlayers(const QString& white, const QString& black);
    void setCurrentPly(int ply);
    [[nodiscard]] QString countText(tempo::core::Color color, MoveRating rating) const;

signals:
    /// A position of the game, by its number of moves.
    void plySelected(int ply);
    void practiceRequested(tempo::core::Color side);
    void reviewRequested();
    void reviewStopped();

protected:
    void changeEvent(QEvent* event) override;

private:
    struct Side {
        QString name;
        QLabel* nameLabel = nullptr;
        QLabel* accuracy = nullptr;
        QPushButton* practice = nullptr;
        std::array<QToolButton*, std::size(kEngineRatings)> counts{};
    };

    [[nodiscard]] Side& sideOf(tempo::core::Color color);
    void fill(tempo::core::Color color);
    /// Goes to the next move of this side with this rating.
    void showNext(tempo::core::Color color, MoveRating rating);

    GameReview review_;
    int currentPly_ = 0;
    bool running_ = false;
    std::array<Side, 2> sides_;
    EvalGraph* graph_ = nullptr;
    QLabel* hint_ = nullptr;
    ReviewStarter* starter_ = nullptr;
    QFrame* card_ = nullptr;
};

}  // namespace tempo::gui
