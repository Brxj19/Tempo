#pragma once

#include <optional>
#include <vector>

#include <QWidget>

#include "db/game_database.hpp"
#include "engine/engine.hpp"

class QLabel;
class QPushButton;

namespace tempo::gui {

class ChessLabel;

/// Rows that are drawn, with a line above each. A click on one, or Enter, chooses it.
class RowList : public QWidget {
    Q_OBJECT

public:
    explicit RowList(QWidget* parent = nullptr);

    [[nodiscard]] QRect rowRect(int row) const;
    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

signals:
    void rowChosen(int row);

protected:
    [[nodiscard]] virtual int rowCount() const = 0;
    /// The painter has the font and the colour of common text.
    virtual void paintRow(QPainter& painter, int row, const QRect& area) = 0;
    [[nodiscard]] virtual QString rowTip(int) const { return {}; }
    [[nodiscard]] virtual int headerHeight() const { return 0; }
    virtual void paintHeader(QPainter&, const QRect&) {}
    void rowsChanged();

    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    [[nodiscard]] int rowHeight() const;
    [[nodiscard]] int rowAt(const QPoint& point) const;

    int hovered_ = -1;
    /// The row that Enter chooses, for people who use no mouse.
    int marked_ = 0;
};

struct OpeningMove {
    tempo::core::Move move;
    QString san;
    /// The name of the position after the move, or nothing.
    QString opening;
    tempo::db::MoveStatistics statistics;
    std::optional<tempo::engine::SearchScore> scoreForWhite;
};

/// The moves from a position with their openings, scores, and how the games with them ended.
class OpeningMoveList : public RowList {
    Q_OBJECT

public:
    using RowList::RowList;

    /// `gameMove` is what the shown game went on with.
    void setMoves(std::vector<OpeningMove> moves, const std::optional<tempo::core::Move>& gameMove);
    void setScore(int row, const tempo::engine::SearchScore& scoreForWhite);
    [[nodiscard]] const std::vector<OpeningMove>& moves() const;
    /// "Bc5, Giuoco Piano, +0.1, 52 games: 48% White, 17% draws, 35% Black", a line for each move.
    [[nodiscard]] QString plainText() const;

protected:
    [[nodiscard]] int rowCount() const override;
    void paintRow(QPainter& painter, int row, const QRect& area) override;
    [[nodiscard]] QString rowTip(int row) const override;
    [[nodiscard]] int headerHeight() const override;
    void paintHeader(QPainter& painter, const QRect& area) override;

private:
    struct Columns {
        QRect move;
        QRect opening;
        QRect score;
        QRect games;
        QRect results;
    };

    [[nodiscard]] Columns columnsOf(const QRect& area) const;
    void paintResults(QPainter& painter, const QRect& area, const tempo::db::MoveStatistics& statistics) const;

    std::vector<OpeningMove> moves_;
    std::optional<tempo::core::Move> gameMove_;
};

/// "Anna – Ben, 1-0, 28 Dec 2026".
class NewestGameList : public RowList {
    Q_OBJECT

public:
    using RowList::RowList;

    void setGames(std::vector<tempo::db::GameInfo> games);
    [[nodiscard]] const std::vector<tempo::db::GameInfo>& games() const;

protected:
    [[nodiscard]] int rowCount() const override;
    void paintRow(QPainter& painter, int row, const QRect& area) override;

private:
    std::vector<tempo::db::GameInfo> games_;
};

/// What was played from the shown position, in the user's own games or as a named opening.
class OpeningsPanel : public QWidget {
    Q_OBJECT

public:
    enum class Source { MyGames, NamedOpenings };

    explicit OpeningsPanel(QWidget* parent = nullptr);

    [[nodiscard]] Source source() const;
    void setSource(Source source);
    /// "3. Bc4", or nothing for the first position. `games` is the number of games that went on from here.
    void setPosition(const QString& move, int games);
    /// `message` stands in place of the moves when there are none.
    void setMoves(std::vector<OpeningMove> moves, const std::optional<tempo::core::Move>& gameMove, const QString& message);
    void setNewestGames(std::vector<tempo::db::GameInfo> games);
    [[nodiscard]] OpeningMoveList* moves() const;
    [[nodiscard]] NewestGameList* newestGames() const;

signals:
    void sourceChanged();
    void moveChosen(const tempo::core::Move& move);
    void gameChosen(qint64 id);
    void allGamesRequested();
    void importRequested();

private:
    QPushButton* myGames_ = nullptr;
    QPushButton* named_ = nullptr;
    ChessLabel* title_ = nullptr;
    QLabel* count_ = nullptr;
    QLabel* message_ = nullptr;
    OpeningMoveList* moves_ = nullptr;
    QWidget* newestCard_ = nullptr;
    NewestGameList* newest_ = nullptr;
};

}  // namespace tempo::gui
