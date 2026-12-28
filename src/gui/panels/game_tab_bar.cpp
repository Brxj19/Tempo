#include "gui/panels/game_tab_bar.hpp"

#include <algorithm>

#include <QMouseEvent>
#include <QPainter>
#include <QSignalBlocker>

#include "gui/style_manager.hpp"

namespace tempo::gui {
namespace {

constexpr int kSmallestTab = 90;
constexpr int kLargestTab = 230;
constexpr int kDotSide = 8;

QIcon dotIcon(GameTabBar::Mark mark, qreal ratio) {
    if (mark == GameTabBar::Mark::None) {
        return {};
    }
    QPixmap pixmap((QSizeF(kDotSide, kDotSide) * ratio).toSize());
    pixmap.setDevicePixelRatio(ratio);
    pixmap.fill(Qt::transparent);
    if (mark != GameTabBar::Mark::Quiet) {
        const StyleTokens tokens = currentStyleTokens();
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(mark == GameTabBar::Mark::YourTurn ? tokens.accent : tokens.warning);
        painter.drawEllipse(QRectF(0, 0, kDotSide, kDotSide));
    }
    return QIcon(pixmap);
}

}  // namespace

GameTabBar::GameTabBar(QWidget* parent) : QTabBar(parent) {
    setObjectName(QStringLiteral("game_tab_bar"));
    setAccessibleName(QStringLiteral("Open games"));
    setAutoHide(true);
    setTabsClosable(true);
    setMovable(true);
    setExpanding(false);
    setDrawBase(false);
    setUsesScrollButtons(true);
    setElideMode(Qt::ElideRight);
    setIconSize(QSize(kDotSide, kDotSide));
    // The arrow keys go through the moves of the game, not through the tabs.
    setFocusPolicy(Qt::NoFocus);
    connect(this, &QTabBar::currentChanged, this, [this](int index) {
        if (index >= 0) {
            emit gameChosen(gameAt(index));
        }
    });
    connect(this, &QTabBar::tabCloseRequested, this, [this](int index) { emit closeRequested(gameAt(index)); });
}

void GameTabBar::addGame(int id) {
    const QSignalBlocker blocker(this);
    setTabData(addTab({}), id);
}

void GameTabBar::removeGame(int id) {
    const QSignalBlocker blocker(this);
    removeTab(indexOfGame(id));
}

void GameTabBar::setGame(int id, const QString& title, const QString& details, Mark mark) {
    const int index = indexOfGame(id);
    // A single & would underline the next letter
    QString text = title;
    text.replace('&', QStringLiteral("&&"));
    if (tabText(index) != text) {
        setTabText(index, text);
    }
    setTabToolTip(index, details);
    setTabIcon(index, dotIcon(mark, devicePixelRatioF()));
    setAccessibleTabName(index, details);
}

void GameTabBar::setCurrentGame(int id) {
    const QSignalBlocker blocker(this);
    setCurrentIndex(indexOfGame(id));
}

int GameTabBar::gameAt(int index) const {
    return tabData(index).toInt();
}

int GameTabBar::indexOfGame(int id) const {
    for (int index = 0; index < count(); ++index) {
        if (gameAt(index) == id) {
            return index;
        }
    }
    return -1;
}

void GameTabBar::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::MiddleButton && tabAt(event->position().toPoint()) >= 0) {
        emit tabCloseRequested(tabAt(event->position().toPoint()));
        return;
    }
    QTabBar::mouseReleaseEvent(event);
}

QSize GameTabBar::tabSizeHint(int index) const {
    const QSize size = QTabBar::tabSizeHint(index);
    return {std::clamp(size.width(), kSmallestTab, kLargestTab), size.height()};
}

QSize GameTabBar::minimumTabSizeHint(int index) const {
    return tabSizeHint(index);
}

}  // namespace tempo::gui
