#include "gui/panels/openings_panel.hpp"

#include <algorithm>
#include <cmath>

#include <QButtonGroup>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include "gui/analysis_text.hpp"
#include "gui/chess_text.hpp"
#include "gui/dialogs/database_dialog.hpp"
#include "gui/style_manager.hpp"

namespace tempo::gui {
namespace {

constexpr int kSide = 6;
constexpr int kColumnGap = 10;
constexpr int kRowPadding = 8;
/// Below this width the results get less room and a shorter title.
constexpr int kWide = 440;

int percent(int part, int whole) {
    return static_cast<int>(std::lround(100.0 * part / whole));
}

QFont boldOf(const QFont& font, double scale = 1.0) {
    QFont bold = font;
    bold.setBold(true);
    bold.setPointSizeF(bold.pointSizeF() * scale);
    return bold;
}

}  // namespace

RowList::RowList(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setFocusPolicy(Qt::TabFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

int RowList::rowHeight() const {
    return fontMetrics().height() + 2 * kRowPadding;
}

QRect RowList::rowRect(int row) const {
    return {0, headerHeight() + row * rowHeight(), width(), rowHeight()};
}

int RowList::rowAt(const QPoint& point) const {
    const int below = point.y() - headerHeight();
    const int row = below / rowHeight();
    return below >= 0 && row < rowCount() ? row : -1;
}

QSize RowList::sizeHint() const {
    return {300, headerHeight() + rowCount() * rowHeight()};
}

QSize RowList::minimumSizeHint() const {
    return {160, sizeHint().height()};
}

void RowList::rowsChanged() {
    hovered_ = -1;
    marked_ = 0;
    updateGeometry();
    update();
}

void RowList::paintEvent(QPaintEvent*) {
    const StyleTokens tokens = currentStyleTokens();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(tokens.textMuted);
    paintHeader(painter, QRect(0, 0, width(), headerHeight()));
    for (int row = 0; row < rowCount(); ++row) {
        const QRect area = rowRect(row);
        if (row == hovered_ || (hasFocus() && row == marked_)) {
            painter.fillRect(area, tokens.surfaceRaised);
        }
        painter.setFont(font());
        painter.setPen(tokens.textPrimary);
        painter.save();
        paintRow(painter, row, area);
        painter.restore();
        painter.setPen(QPen(tokens.border, 1));
        painter.drawLine(0, area.top(), width(), area.top());
    }
}

void RowList::mousePressEvent(QMouseEvent* event) {
    if (const int row = rowAt(event->position().toPoint()); row >= 0 && event->button() == Qt::LeftButton) {
        emit rowChosen(row);
    }
}

void RowList::mouseMoveEvent(QMouseEvent* event) {
    hovered_ = rowAt(event->position().toPoint());
    setToolTip(hovered_ >= 0 ? rowTip(hovered_) : QString());
    setCursor(hovered_ >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
    update();
}

void RowList::leaveEvent(QEvent* event) {
    QWidget::leaveEvent(event);
    hovered_ = -1;
    update();
}

void RowList::keyPressEvent(QKeyEvent* event) {
    const int step = event->key() == Qt::Key_Down ? 1 : event->key() == Qt::Key_Up ? -1 : 0;
    if (step != 0 && rowCount() > 0) {
        marked_ = std::clamp(marked_ + step, 0, rowCount() - 1);
        update();
    } else if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) && marked_ < rowCount()) {
        emit rowChosen(marked_);
    } else {
        QWidget::keyPressEvent(event);
    }
}

void RowList::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
        updateGeometry();
    }
}

void OpeningMoveList::setMoves(std::vector<OpeningMove> moves, const std::optional<tempo::core::Move>& gameMove) {
    moves_ = std::move(moves);
    gameMove_ = gameMove;
    setAccessibleDescription(plainText());
    rowsChanged();
}

void OpeningMoveList::setScore(int row, const tempo::engine::SearchScore& scoreForWhite) {
    if (row >= 0 && row < rowCount()) {
        moves_[static_cast<std::size_t>(row)].scoreForWhite = scoreForWhite;
        setAccessibleDescription(plainText());
        update();
    }
}

const std::vector<OpeningMove>& OpeningMoveList::moves() const {
    return moves_;
}

QString OpeningMoveList::rowTip(int row) const {
    // Long names are cut in a narrow list.
    return plainText().section('\n', row, row);
}

int OpeningMoveList::rowCount() const {
    return static_cast<int>(moves_.size());
}

QString OpeningMoveList::plainText() const {
    QStringList lines;
    for (const OpeningMove& move : moves_) {
        QStringList parts{move.san};
        if (!move.opening.isEmpty()) {
            parts.push_back(move.opening);
        }
        if (move.scoreForWhite.has_value()) {
            parts.push_back(shortScore(*move.scoreForWhite));
        }
        const tempo::db::MoveStatistics& results = move.statistics;
        const int decided = results.whiteWins + results.draws + results.blackWins;
        QString games = results.games() == 1 ? QStringLiteral("1 game") : QStringLiteral("%1 games").arg(results.games());
        if (decided > 0) {
            games += QStringLiteral(": %1% White, %2% draws, %3% Black")
                         .arg(percent(results.whiteWins, decided))
                         .arg(percent(results.draws, decided))
                         .arg(percent(results.blackWins, decided));
        }
        parts.push_back(games);
        lines.push_back(parts.join(QStringLiteral(", ")));
    }
    return lines.join('\n');
}

int OpeningMoveList::headerHeight() const {
    return fontMetrics().height() + 8;
}

OpeningMoveList::Columns OpeningMoveList::columnsOf(const QRect& area) const {
    const auto widthOf = [&](const QString& text) { return fontMetrics().horizontalAdvance(text); };
    double widest = widthOf(QStringLiteral("Move"));
    for (const OpeningMove& shown : moves_) {
        widest = std::max(widest, chessTextWidth(boldOf(font()), shown.san));
    }
    const int move = static_cast<int>(widest) + 2;
    // A little more than the text needs, because widths are rounded.
    const int score = std::max(widthOf(QStringLiteral("Engine")), widthOf(QStringLiteral("+10.5"))) + 2;
    const int games = std::max(widthOf(QStringLiteral("Games")), widthOf(QStringLiteral("9999"))) + 2;
    const int results = area.width() * (area.width() < kWide ? 27 : 31) / 100;
    Columns columns;
    int right = area.right() + 1 - kSide;
    const auto takeRight = [&](int width) {
        const QRect column(right - width, area.top(), width, area.height());
        right -= width + kColumnGap;
        return column;
    };
    columns.results = takeRight(results);
    columns.games = takeRight(games);
    columns.score = takeRight(score);
    columns.move = QRect(area.left() + kSide, area.top(), move, area.height());
    const int left = columns.move.right() + 1 + kColumnGap;
    columns.opening = QRect(left, area.top(), std::max(0, right - left), area.height());
    return columns;
}

void OpeningMoveList::paintHeader(QPainter& painter, const QRect& area) {
    const Columns columns = columnsOf(area);
    const auto write = [&](const QRect& column, const QString& text) {
        painter.drawText(column, Qt::AlignLeft | Qt::AlignTop, painter.fontMetrics().elidedText(text, Qt::ElideRight, column.width()));
    };
    write(columns.move, QStringLiteral("Move"));
    write(columns.opening, QStringLiteral("Opening"));
    write(columns.score, QStringLiteral("Engine"));
    write(columns.games, QStringLiteral("Games"));
    const QString all = QStringLiteral("White wins, draw, Black wins");
    write(columns.results, painter.fontMetrics().horizontalAdvance(all) <= columns.results.width() ? all : QStringLiteral("Results"));
}

void OpeningMoveList::paintRow(QPainter& painter, int row, const QRect& area) {
    const StyleTokens tokens = currentStyleTokens();
    const OpeningMove& move = moves_[static_cast<std::size_t>(row)];
    if (gameMove_.has_value() && move.move == *gameMove_) {
        painter.fillRect(area, blended(tokens.accent, tokens.surface, 0.25));
    }
    const Columns columns = columnsOf(area);
    painter.setFont(boldOf(font()));
    drawChessText(painter, columns.move, move.san);
    painter.setFont(font());
    painter.setPen(tokens.textSecondary);
    painter.drawText(columns.opening, Qt::AlignLeft | Qt::AlignVCenter,
        painter.fontMetrics().elidedText(move.opening, Qt::ElideRight, columns.opening.width()));
    painter.setPen(tokens.textPrimary);
    if (move.scoreForWhite.has_value()) {
        painter.drawText(columns.score, Qt::AlignLeft | Qt::AlignVCenter, shortScore(*move.scoreForWhite));
    }
    if (move.statistics.games() > 0) {
        painter.drawText(columns.games, Qt::AlignLeft | Qt::AlignVCenter, QString::number(move.statistics.games()));
        paintResults(painter, columns.results.adjusted(0, kRowPadding - 1, 0, 1 - kRowPadding), move.statistics);
    }
}

void OpeningMoveList::paintResults(
    QPainter& painter, const QRect& area, const tempo::db::MoveStatistics& statistics) const {
    const int decided = statistics.whiteWins + statistics.draws + statistics.blackWins;
    if (decided == 0) {
        return;
    }
    // The same colours in both themes, because they mean the pieces.
    const struct {
        int games;
        QColor color;
        QColor text;
    } parts[] = {{statistics.whiteWins, QColor(0xe8, 0xe6, 0xe1), QColor(0x26, 0x24, 0x21)},
        {statistics.draws, QColor(0x8c, 0x85, 0x7d), QColor(0x1c, 0x1b, 0x19)},
        {statistics.blackWins, QColor(0x47, 0x43, 0x3f), QColor(0xe8, 0xe6, 0xe1)}};
    QPainterPath shape;
    shape.addRoundedRect(QRectF(area), 4, 4);
    painter.setClipPath(shape);
    painter.setFont(boldOf(font(), 0.8));
    double left = area.left();
    for (const auto& part : parts) {
        const double width = static_cast<double>(area.width()) * part.games / decided;
        const QRectF piece(left, area.top(), width, area.height());
        painter.fillRect(piece, part.color);
        const QString text = QString::number(percent(part.games, decided)) + '%';
        if (painter.fontMetrics().horizontalAdvance(text) + 4 <= width) {
            painter.setPen(part.text);
            painter.drawText(piece, Qt::AlignCenter, text);
        }
        left += width;
    }
    painter.setClipping(false);
    painter.setPen(QPen(currentStyleTokens().border, 1));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(shape);
}

void NewestGameList::setGames(std::vector<tempo::db::GameInfo> games) {
    games_ = std::move(games);
    rowsChanged();
}

const std::vector<tempo::db::GameInfo>& NewestGameList::games() const {
    return games_;
}

int NewestGameList::rowCount() const {
    return static_cast<int>(games_.size());
}

void NewestGameList::paintRow(QPainter& painter, int row, const QRect& area) {
    const tempo::db::GameInfo& game = games_[static_cast<std::size_t>(row)];
    const int date = fontMetrics().horizontalAdvance(QStringLiteral("28 Dec 2026"));
    const QFont bold = boldOf(font());
    const int result = QFontMetrics(bold).horizontalAdvance(QStringLiteral("\u00bd\u2013\u00bd"));
    const QRect dateArea(area.right() + 1 - date - kSide, area.top(), date, area.height());
    const QRect resultArea(dateArea.left() - result - 2 * kColumnGap, area.top(), result, area.height());
    const QRect names(area.left() + kSide, area.top(), resultArea.left() - area.left() - kSide - kColumnGap, area.height());
    painter.drawText(names, Qt::AlignLeft | Qt::AlignVCenter,
        painter.fontMetrics().elidedText(game.white + QStringLiteral(" \u2013 ") + game.black, Qt::ElideRight, names.width()));
    painter.setPen(currentStyleTokens().textMuted);
    painter.drawText(dateArea, Qt::AlignLeft | Qt::AlignVCenter, dateText(game.date));
    painter.setPen(currentStyleTokens().textPrimary);
    painter.setFont(bold);
    painter.drawText(resultArea, Qt::AlignLeft | Qt::AlignVCenter, resultText(game.result));
}

OpeningsPanel::OpeningsPanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    const auto link = [](const QString& text, QWidget* owner) {
        auto* button = new QPushButton(text, owner);
        button->setObjectName(QStringLiteral("link_button"));
        button->setCursor(Qt::PointingHandCursor);
        return button;
    };
    auto* sources = new QHBoxLayout;
    auto* group = new QButtonGroup(this);
    const auto pill = [&](const QString& text, const QString& tip) {
        auto* button = new QPushButton(text, this);
        button->setObjectName(QStringLiteral("pill_button"));
        button->setCheckable(true);
        button->setToolTip(tip);
        group->addButton(button);
        sources->addWidget(button);
        return button;
    };
    myGames_ = pill(QStringLiteral("My games"), QStringLiteral("What was played from here in the games of your database"));
    named_ = pill(QStringLiteral("Named openings"), QStringLiteral("The moves that lead to an opening with a name"));
    myGames_->setChecked(true);
    sources->addStretch(1);
    auto* import = link(QStringLiteral("Choose PGN files\u2026"), this);
    import->setToolTip(QStringLiteral("Add the games of PGN files to your database"));
    sources->addWidget(import);
    layout->addLayout(sources);
    connect(group, &QButtonGroup::buttonToggled, this, [this](QAbstractButton*, bool checked) {
        if (checked) {
            emit sourceChanged();
        }
    });
    connect(import, &QPushButton::clicked, this, &OpeningsPanel::importRequested);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    layout->addWidget(scroll, 1);
    auto* content = new QWidget(scroll);
    scroll->setWidget(content);
    auto* cards = new QVBoxLayout(content);
    cards->setContentsMargins(0, 0, 0, 0);
    cards->setSpacing(8);
    const auto card = [&](QVBoxLayout*& inside) {
        auto* frame = new QFrame(content);
        frame->setProperty("tempoRole", "card");
        inside = new QVBoxLayout(frame);
        inside->setContentsMargins(14, 12, 14, 12);
        inside->setSpacing(8);
        cards->addWidget(frame);
        return frame;
    };

    QVBoxLayout* inside = nullptr;
    QFrame* movesCard = card(inside);
    auto* titleRow = new QHBoxLayout;
    title_ = new ChessLabel(movesCard);
    title_->setProperty("tempoRole", "heading");
    count_ = new QLabel(movesCard);
    count_->setProperty("tempoRole", "muted");
    titleRow->addWidget(title_, 1);
    titleRow->addWidget(count_);
    inside->addLayout(titleRow);
    message_ = new QLabel(movesCard);
    message_->setProperty("tempoRole", "secondary");
    message_->setWordWrap(true);
    inside->addWidget(message_);
    moves_ = new OpeningMoveList(movesCard);
    moves_->setAccessibleName(QStringLiteral("Moves from here"));
    connect(moves_, &RowList::rowChosen, this,
        [this](int row) { emit moveChosen(moves_->moves()[static_cast<std::size_t>(row)].move); });
    inside->addWidget(moves_);

    newestCard_ = card(inside);
    auto* newestRow = new QHBoxLayout;
    auto* newestTitle = new QLabel(QStringLiteral("Newest games from here"), newestCard_);
    newestTitle->setProperty("tempoRole", "heading");
    auto* all = link(QStringLiteral("Show all"), newestCard_);
    connect(all, &QPushButton::clicked, this, &OpeningsPanel::allGamesRequested);
    newestRow->addWidget(newestTitle, 1);
    newestRow->addWidget(all);
    inside->addLayout(newestRow);
    newest_ = new NewestGameList(newestCard_);
    newest_->setAccessibleName(QStringLiteral("Newest games from here"));
    connect(newest_, &RowList::rowChosen, this,
        [this](int row) { emit gameChosen(newest_->games()[static_cast<std::size_t>(row)].id); });
    inside->addWidget(newest_);
    cards->addStretch(1);
}

OpeningsPanel::Source OpeningsPanel::source() const {
    return named_->isChecked() ? Source::NamedOpenings : Source::MyGames;
}

void OpeningsPanel::setSource(Source source) {
    (source == Source::MyGames ? myGames_ : named_)->setChecked(true);
}

void OpeningsPanel::setPosition(const QString& move, int games) {
    title_->setText(move.isEmpty() ? QStringLiteral("From the first position") : QStringLiteral("After ") + move);
    count_->setText(games == 0 ? QString()
        : games == 1 ? QStringLiteral("1 game") : QStringLiteral("%1 games").arg(games));
}

void OpeningsPanel::setMoves(
    std::vector<OpeningMove> moves, const std::optional<tempo::core::Move>& gameMove, const QString& message) {
    message_->setText(message);
    message_->setVisible(moves.empty());
    moves_->setVisible(!moves.empty());
    moves_->setMoves(std::move(moves), gameMove);
}

void OpeningsPanel::setNewestGames(std::vector<tempo::db::GameInfo> games) {
    newestCard_->setVisible(!games.empty());
    newest_->setGames(std::move(games));
}

OpeningMoveList* OpeningsPanel::moves() const {
    return moves_;
}

NewestGameList* OpeningsPanel::newestGames() const {
    return newest_;
}

}  // namespace tempo::gui
