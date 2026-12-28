#pragma once

#include <QTabBar>

namespace tempo::gui {

/// One tab per game above the board, like the files in a code editor. The bar appears with the second game,
/// so a single game leaves the whole height to the board.
class GameTabBar : public QTabBar {
    Q_OBJECT

public:
    /// None keeps no room for the dot, Quiet keeps it free.
    enum class Mark { None, Quiet, YourTurn, Finished };

    explicit GameTabBar(QWidget* parent = nullptr);

    void addGame(int id);
    void removeGame(int id);
    void setGame(int id, const QString& title, const QString& details, Mark mark);
    void setCurrentGame(int id);
    [[nodiscard]] int gameAt(int index) const;
    [[nodiscard]] int indexOfGame(int id) const;

signals:
    void gameChosen(int id);
    void closeRequested(int id);

protected:
    void mouseReleaseEvent(QMouseEvent* event) override;
    [[nodiscard]] QSize tabSizeHint(int index) const override;
    [[nodiscard]] QSize minimumTabSizeHint(int index) const override;
};

}  // namespace tempo::gui
