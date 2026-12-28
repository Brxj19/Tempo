#pragma once

#include <vector>

#include <QAbstractScrollArea>
#include <QFont>

#include "gui/game_review.hpp"

namespace tempo::gui {

/// A piece of the move text: a move that can be clicked, or only words such as a move number.
struct MoveToken {
    /// The position after the move, or -1 for words.
    int node = -1;
    /// A move without its rating, which is drawn as an icon.
    QString text;
    MoveRating rating = MoveRating::None;
    QString toolTip;
};

struct MoveBlock {
    enum class Kind : std::uint8_t {
        Game,
        Variation,
        /// What was better than a bad move.
        Note,
        /// The user's own words about a move.
        Comment
    };
    Kind kind = Kind::Game;
    std::vector<MoveToken> tokens;
    /// Only in a note: what a click shows.
    int notePly = 0;
    /// Only in a comment: the move that it is about.
    int commentNode = -1;
    /// The variation that is on the board. It has a line on top with what can be done.
    bool active = false;
};

/// The moves of a game as running text, with boxes for variations and notes between them.
class MoveText : public QAbstractScrollArea {
    Q_OBJECT

public:
    explicit MoveText(QWidget* parent = nullptr);

    void setBlocks(std::vector<MoveBlock> blocks, int currentNode);
    /// All of it as text, a line for each block.
    [[nodiscard]] QString plainText() const;
    [[nodiscard]] int currentNode() const;
    /// Where a move stands, in the viewport. Empty when it isn't there.
    [[nodiscard]] QRect moveRect(int node) const;
    [[nodiscard]] QRect noteRect(int ply) const;
    [[nodiscard]] QRect backRect() const;

signals:
    void moveClicked(int node);
    void noteClicked(int ply);
    void backClicked();
    /// A right click on a move, or a click on the dots of the shown variation.
    void menuRequested(int node, const QPoint& globalPosition);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    bool viewportEvent(QEvent* event) override;

private:
    enum class Part : std::uint8_t { Word, Move, Note, Back, Menu };
    struct Piece {
        Part part = Part::Word;
        QRect area;
        std::size_t block = 0;
        std::size_t token = 0;
    };
    /// A line of a note or a comment.
    struct Line {
        QRect area;
        QString text;
        bool strong = false;
    };
    struct Box {
        QRect area;
        std::size_t block = 0;
    };

    void layOut();
    void showCurrentMove();
    [[nodiscard]] QFont fontOf(const MoveBlock& block, const MoveToken& token) const;
    /// The piece under a point of the viewport.
    [[nodiscard]] const Piece* pieceAt(const QPoint& point) const;
    [[nodiscard]] const MoveToken& tokenOf(const Piece& piece) const;
    [[nodiscard]] QPoint offset() const;
    [[nodiscard]] int iconSide() const;

    std::vector<MoveBlock> blocks_;
    std::vector<Piece> pieces_;
    std::vector<Box> boxes_;
    std::vector<Line> lines_;
    int currentNode_ = 0;
    int contentHeight_ = 0;
    QRect hovered_;
};

}  // namespace tempo::gui
