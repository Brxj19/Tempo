#pragma once

#include <array>
#include <vector>

#include <QWidget>

#include "gui/dialogs/game_details_dialog.hpp"
#include "gui/move_rating.hpp"
#include "pgn/drawing.hpp"
#include "pgn/game_tree.hpp"

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QToolButton;

namespace tempo::gui {

class ChessLabel;

/// What the user wrote about the moves of a game, a row for each: the move with its mark, and the words.
class NoteList : public QWidget {
    Q_OBJECT

public:
    explicit NoteList(QWidget* parent = nullptr);

    void setGame(const tempo::pgn::GameTree& game, int node);
    [[nodiscard]] int count() const;
    /// "4. Nxe5?? A trap.", a line for each note.
    [[nodiscard]] QString plainText() const;
    [[nodiscard]] QRect noteRect(int row) const;

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

signals:
    void nodeSelected(int node);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;

private:
    struct Row {
        int node = 0;
        QString move;
        MoveRating mark = MoveRating::None;
        QString words;
        QStringList lines;
        QRect area;
    };

    void layOut();
    [[nodiscard]] int rowAt(const QPoint& point) const;
    [[nodiscard]] int moveWidth() const;

    std::vector<Row> rows_;
    int currentNode_ = 0;
};

/// Everything that belongs to the words of the user: a note and a mark for the shown move, all notes of the game,
/// and who played it.
class NotesPanel : public QWidget {
    Q_OBJECT

public:
    /// Where the notes go.
    enum class Storage { Database, OnlyHere };

    explicit NotesPanel(QWidget* parent = nullptr);

    /// `game` tells the games apart, so that a text that is written right now is not disturbed.
    void setGame(int game, const tempo::pgn::GameTree& tree, int node, const std::vector<tempo::pgn::Drawing>& drawings);
    void setDetails(const GameDetails& details);
    void setStorage(Storage storage, bool canSave);
    [[nodiscard]] QPlainTextEdit* editor() const;
    [[nodiscard]] NoteList* list() const;

signals:
    void wordsChanged(int node, const QString& words);
    /// The user gave the shown move this mark, or took it away.
    void markToggled(tempo::gui::MoveRating mark);
    void drawingsCleared();
    /// Escape gives the keys back to the board.
    void writingEnded();
    void nodeSelected(int node);
    void editDetailsRequested();
    void saveRequested();

protected:
    void changeEvent(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void updateMarkButtons();
    void showDrawings(const std::vector<tempo::pgn::Drawing>& drawings);

    int game_ = -1;
    int node_ = -1;
    MoveRating mark_ = MoveRating::None;
    ChessLabel* title_ = nullptr;
    QLabel* savedLabel_ = nullptr;
    QPushButton* saveButton_ = nullptr;
    std::array<QToolButton*, std::size(kUserMarks)> marks_{};
    QPlainTextEdit* editor_ = nullptr;
    QWidget* drawings_ = nullptr;
    QLabel* arrows_ = nullptr;
    QLabel* circles_ = nullptr;
    QLabel* count_ = nullptr;
    QLabel* empty_ = nullptr;
    NoteList* list_ = nullptr;
    std::array<QLabel*, 6> details_{};
};

/// "4. Nxe5" or "3... Nd4", and "the start position" for the start.
[[nodiscard]] QString moveName(const tempo::pgn::GameTree& tree, int node);

}  // namespace tempo::gui
