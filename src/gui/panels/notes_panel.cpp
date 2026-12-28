#include "gui/panels/notes_panel.hpp"

#include <algorithm>

#include <QEvent>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QSignalBlocker>
#include <QToolButton>
#include <QVBoxLayout>

#include "gui/board/board_widget.hpp"
#include "gui/chess_text.hpp"
#include "gui/dialogs/database_dialog.hpp"
#include "gui/rating_icon.hpp"
#include "gui/style_manager.hpp"
#include "pgn/note.hpp"

namespace tempo::gui {
namespace {

constexpr int kIconSide = 24;
constexpr int kRowPadding = 8;
constexpr int kEditorLines = 4;

MoveRating markOf(const std::vector<int>& nags) {
    for (const int nag : nags) {
        if (const MoveRating mark = ratingFromNag(nag); mark != MoveRating::None) {
            return mark;
        }
    }
    return MoveRating::None;
}

QString wordsAt(const tempo::pgn::GameTree& tree, int node) {
    return QString::fromStdString(tempo::pgn::wordsOf(tree.node(node).comments));
}

/// The moves in the order in which the move list shows them: a move, what could be played instead, and what follows.
void collect(const tempo::pgn::GameTree& tree, int node, std::vector<int>& found) {
    while (!tree.node(node).children.empty()) {
        const std::vector<int>& children = tree.node(node).children;
        const auto note = [&](int id) {
            if (markOf(tree.node(id).nags) != MoveRating::None || !wordsAt(tree, id).isEmpty()) {
                found.push_back(id);
            }
        };
        note(children.front());
        for (std::size_t index = 1; index < children.size(); ++index) {
            note(children[index]);
            collect(tree, children[index], found);
        }
        node = children.front();
    }
}

QFrame* newCard(QWidget* parent) {
    auto* card = new QFrame(parent);
    card->setProperty("tempoRole", "card");
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(8);
    return card;
}

QPushButton* newLink(const QString& text, QWidget* parent) {
    auto* link = new QPushButton(text, parent);
    link->setObjectName(QStringLiteral("link_button"));
    link->setCursor(Qt::PointingHandCursor);
    return link;
}

}  // namespace

QString moveName(const tempo::pgn::GameTree& tree, int node) {
    const auto& shown = tree.node(node);
    if (shown.parent < 0) {
        return QStringLiteral("the start position");
    }
    const tempo::core::Board& before = tree.node(shown.parent).board;
    const bool white = before.sideToMove() == tempo::core::Color::White;
    return QString::number(before.fullmoveNumber()) + (white ? QStringLiteral(". ") : QStringLiteral("... ")) +
        QString::fromStdString(shown.san);
}

NoteList::NoteList(QWidget* parent) : QWidget(parent) {
    setAccessibleName(QStringLiteral("All notes in this game"));
    setMouseTracking(true);
    QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setSizePolicy(policy);
}

void NoteList::setGame(const tempo::pgn::GameTree& game, int node) {
    currentNode_ = node;
    std::vector<int> noted;
    if (!wordsAt(game, tempo::pgn::GameTree::kStart).isEmpty()) {
        noted.push_back(tempo::pgn::GameTree::kStart);
    }
    collect(game, tempo::pgn::GameTree::kStart, noted);
    rows_.clear();
    for (const int id : noted) {
        const QString name = id == tempo::pgn::GameTree::kStart ? QStringLiteral("Start") : moveName(game, id);
        rows_.push_back({id, name, markOf(game.node(id).nags), wordsAt(game, id), {}, {}});
    }
    layOut();
    setAccessibleDescription(plainText());
}

int NoteList::count() const {
    return static_cast<int>(rows_.size());
}

QString NoteList::plainText() const {
    QStringList lines;
    for (const Row& row : rows_) {
        lines.push_back((row.move + ratingMark(row.mark) + ' ' + row.words).trimmed());
    }
    return lines.join('\n');
}

QRect NoteList::noteRect(int row) const {
    return rows_[static_cast<std::size_t>(row)].area;
}

int NoteList::moveWidth() const {
    QFont bold = font();
    bold.setBold(true);
    double widest = 0;
    for (const Row& row : rows_) {
        widest = std::max(widest, chessTextWidth(bold, row.move));
    }
    return static_cast<int>(widest) + fontMetrics().height() + 24;
}

void NoteList::layOut() {
    const int left = moveWidth();
    int y = 0;
    for (Row& row : rows_) {
        row.lines = wrappedChessText(font(), row.words, std::max(40, width() - left));
        const int lines = std::max(1, static_cast<int>(row.lines.size()));
        const int height = lines * (fontMetrics().height() + 2) + 2 * kRowPadding;
        row.area = QRect(0, y, width(), height);
        y += height;
    }
    updateGeometry();
    update();
}

QSize NoteList::sizeHint() const {
    return {260, rows_.empty() ? 0 : rows_.back().area.bottom() + 1};
}

QSize NoteList::minimumSizeHint() const {
    return {120, sizeHint().height()};
}

void NoteList::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    layOut();
}

void NoteList::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
        layOut();
    }
}

int NoteList::rowAt(const QPoint& point) const {
    for (std::size_t row = 0; row < rows_.size(); ++row) {
        if (rows_[row].area.contains(point)) {
            return static_cast<int>(row);
        }
    }
    return -1;
}

void NoteList::mousePressEvent(QMouseEvent* event) {
    if (const int row = rowAt(event->position().toPoint()); row >= 0 && event->button() == Qt::LeftButton) {
        emit nodeSelected(rows_[static_cast<std::size_t>(row)].node);
    }
}

void NoteList::mouseMoveEvent(QMouseEvent* event) {
    setCursor(rowAt(event->position().toPoint()) >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
}

void NoteList::paintEvent(QPaintEvent*) {
    const StyleTokens tokens = currentStyleTokens();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QFont bold = font();
    bold.setBold(true);
    const int lineHeight = fontMetrics().height() + 2;
    const int left = moveWidth();
    for (const Row& row : rows_) {
        if (row.node == currentNode_) {
            QColor shown = tokens.accent;
            shown.setAlphaF(0.22F);
            painter.fillRect(row.area, shown);
        }
        painter.setPen(QPen(tokens.border, 1));
        painter.drawLine(0, row.area.top(), width(), row.area.top());
        const int top = row.area.top() + kRowPadding;
        painter.setFont(bold);
        painter.setPen(tokens.textPrimary);
        const double end = drawChessText(painter, QRectF(4, top, left, lineHeight), row.move);
        if (row.mark != MoveRating::None) {
            const double side = fontMetrics().height();
            drawRatingIcon(painter, QRectF(4 + end + 6, top + (lineHeight - side) / 2.0, side, side), row.mark);
        }
        painter.setFont(font());
        painter.setPen(tokens.textSecondary);
        int y = top;
        for (const QString& line : row.lines) {
            drawChessText(painter, QRectF(left, y, width() - left, lineHeight), line);
            y += lineHeight;
        }
    }
}

NotesPanel::NotesPanel(QWidget* parent) : QWidget(parent) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    outer->addWidget(scroll);
    auto* content = new QWidget(scroll);
    scroll->setWidget(content);
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    auto* noteCard = newCard(content);
    auto* noteLayout = static_cast<QVBoxLayout*>(noteCard->layout());
    auto* titleRow = new QHBoxLayout;
    title_ = new ChessLabel(noteCard);
    title_->setProperty("tempoRole", "heading");
    savedLabel_ = new QLabel(noteCard);
    savedLabel_->setProperty("tempoRole", "muted");
    saveButton_ = newLink(QStringLiteral("Save to Database"), noteCard);
    connect(saveButton_, &QPushButton::clicked, this, &NotesPanel::saveRequested);
    titleRow->addWidget(title_, 1);
    titleRow->addWidget(savedLabel_);
    titleRow->addWidget(saveButton_);
    noteLayout->addLayout(titleRow);

    auto* marks = new QHBoxLayout;
    marks->setSpacing(6);
    for (std::size_t index = 0; index < marks_.size(); ++index) {
        const MoveRating mark = kUserMarks[index];
        auto* button = new QToolButton(noteCard);
        button->setObjectName(QStringLiteral("mark_button"));
        button->setIcon(QIcon(ratingPixmap(mark, kIconSide, 3.0)));
        button->setIconSize(QSize(kIconSide, kIconSide));
        button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        button->setCheckable(true);
        button->setFocusPolicy(Qt::TabFocus);
        button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        button->setAccessibleName(markName(mark));
        button->setToolTip(QStringLiteral("Mark this move as %1 (key %2). The same key takes the mark away.")
                               .arg(markName(mark).toLower()).arg(index + 1U));
        connect(button, &QToolButton::clicked, this, [this, mark]() { emit markToggled(mark); });
        QFont small = font();
        small.setPointSizeF(small.pointSizeF() * 0.82);
        button->setFont(small);
        marks->addWidget(button, 1);
        marks_[index] = button;
    }
    noteLayout->addLayout(marks);

    editor_ = new QPlainTextEdit(noteCard);
    editor_->setAccessibleName(QStringLiteral("Your note"));
    editor_->setTabChangesFocus(true);
    editor_->setFixedHeight(kEditorLines * fontMetrics().lineSpacing() + 18);
    connect(editor_, &QPlainTextEdit::textChanged, this, [this]() { emit wordsChanged(node_, editor_->toPlainText()); });
    auto* leave = new QShortcut(QKeySequence(Qt::Key_Escape), editor_, nullptr, nullptr, Qt::WidgetShortcut);
    connect(leave, &QShortcut::activated, this, &NotesPanel::writingEnded);
    noteLayout->addWidget(editor_);

    drawings_ = new QWidget(noteCard);
    auto* drawingsLayout = new QHBoxLayout(drawings_);
    drawingsLayout->setContentsMargins(0, 0, 0, 0);
    drawingsLayout->setSpacing(14);
    arrows_ = new QLabel(drawings_);
    circles_ = new QLabel(drawings_);
    auto* clear = newLink(QStringLiteral("Clear drawings"), drawings_);
    connect(clear, &QPushButton::clicked, this, &NotesPanel::drawingsCleared);
    drawingsLayout->addWidget(arrows_);
    drawingsLayout->addWidget(circles_);
    drawingsLayout->addStretch(1);
    drawingsLayout->addWidget(clear);
    noteLayout->addWidget(drawings_);
    layout->addWidget(noteCard);

    auto* listCard = newCard(content);
    auto* listLayout = static_cast<QVBoxLayout*>(listCard->layout());
    auto* listTitle = new QHBoxLayout;
    auto* heading = new QLabel(QStringLiteral("All notes in this game"), listCard);
    heading->setProperty("tempoRole", "heading");
    count_ = new QLabel(listCard);
    count_->setProperty("tempoRole", "muted");
    listTitle->addWidget(heading, 1);
    listTitle->addWidget(count_);
    listLayout->addLayout(listTitle);
    empty_ = new QLabel(QStringLiteral("No notes yet. Go to a move and write one above, or press 1 to 6 to mark it."), listCard);
    empty_->setProperty("tempoRole", "secondary");
    empty_->setWordWrap(true);
    listLayout->addWidget(empty_);
    list_ = new NoteList(listCard);
    connect(list_, &NoteList::nodeSelected, this, &NotesPanel::nodeSelected);
    listLayout->addWidget(list_);
    layout->addWidget(listCard);

    auto* aboutCard = newCard(content);
    auto* aboutLayout = static_cast<QVBoxLayout*>(aboutCard->layout());
    auto* aboutTitle = new QHBoxLayout;
    auto* about = new QLabel(QStringLiteral("About the game"), aboutCard);
    about->setProperty("tempoRole", "heading");
    auto* edit = newLink(QStringLiteral("Edit"), aboutCard);
    connect(edit, &QPushButton::clicked, this, &NotesPanel::editDetailsRequested);
    aboutTitle->addWidget(about, 1);
    aboutTitle->addWidget(edit);
    aboutLayout->addLayout(aboutTitle);
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(6);
    const char* const names[] = {"White", "Black", "Result", "Event", "Date", "Site"};
    for (int index = 0; index < 6; ++index) {
        auto* name = new QLabel(QLatin1String(names[index]), aboutCard);
        name->setProperty("tempoRole", "muted");
        auto* value = new QLabel(aboutCard);
        value->setTextFormat(Qt::PlainText);
        // A long name is cut, and its tip has all of it.
        value->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        grid->addWidget(name, index % 3, index / 3 * 2);
        grid->addWidget(value, index % 3, index / 3 * 2 + 1);
        details_[static_cast<std::size_t>(index)] = value;
    }
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(3, 1);
    aboutLayout->addLayout(grid);
    layout->addWidget(aboutCard);
    layout->addStretch(1);
    updateMarkButtons();
}

QPlainTextEdit* NotesPanel::editor() const {
    return editor_;
}

NoteList* NotesPanel::list() const {
    return list_;
}

void NotesPanel::setGame(
    int game, const tempo::pgn::GameTree& tree, int node, const std::vector<tempo::pgn::Drawing>& drawings) {
    const bool samePlace = game == game_ && node == node_;
    game_ = game;
    node_ = node;
    title_->setText(QStringLiteral("Your note on ") + moveName(tree, node));
    // The words in the game have no spaces at their end. While someone writes, the field knows better.
    if (const QString words = wordsAt(tree, node); !samePlace || !editor_->hasFocus()) {
        if (editor_->toPlainText().trimmed() != words || !samePlace) {
            const QSignalBlocker blocker(editor_);
            editor_->setPlainText(words);
        }
    }
    editor_->setPlaceholderText(tree.node(node).parent < 0 ? QStringLiteral("Write what you think about this game")
                                                           : QStringLiteral("Write what you think about this move"));
    mark_ = markOf(tree.node(node).nags);
    for (std::size_t index = 0; index < marks_.size(); ++index) {
        marks_[index]->setEnabled(tree.node(node).parent >= 0);
        marks_[index]->setChecked(kUserMarks[index] == mark_);
    }
    showDrawings(drawings);
    list_->setGame(tree, node);
    list_->setVisible(list_->count() > 0);
    empty_->setVisible(list_->count() == 0);
    count_->setText(list_->count() == 0 ? QString()
        : list_->count() == 1 ? QStringLiteral("1 note") : QStringLiteral("%1 notes").arg(list_->count()));
}

void NotesPanel::showDrawings(const std::vector<tempo::pgn::Drawing>& drawings) {
    const auto show = [&](QLabel* label, bool circle, const QString& one, const QString& many) {
        int count = 0;
        QColor color;
        for (const tempo::pgn::Drawing& drawing : drawings) {
            if (drawing.isCircle() == circle) {
                ++count;
                color = brushFor(drawing.color);
            }
        }
        color.setAlpha(255);
        label->setVisible(count > 0);
        label->setText(QStringLiteral("<span style='color:%1'>\u25cf</span>&nbsp; %2")
                           .arg(color.name(), count == 1 ? one : many.arg(count)));
    };
    show(arrows_, false, QStringLiteral("1 arrow"), QStringLiteral("%1 arrows"));
    show(circles_, true, QStringLiteral("1 circle"), QStringLiteral("%1 circles"));
    drawings_->setVisible(!drawings.empty());
}

void NotesPanel::setDetails(const GameDetails& details) {
    const QString values[] = {details.white, details.black, resultText(details.result),
        details.event, dateText(details.date), details.site};
    for (std::size_t index = 0; index < details_.size(); ++index) {
        details_[index]->setText(values[index].isEmpty() ? QStringLiteral("\u2013") : values[index]);
        details_[index]->setToolTip(values[index]);
    }
}

void NotesPanel::setStorage(Storage storage, bool canSave) {
    savedLabel_->setVisible(!canSave);
    savedLabel_->setText(storage == Storage::Database ? QStringLiteral("Saved in your games") : QString());
    saveButton_->setVisible(canSave);
}

void NotesPanel::updateMarkButtons() {
    if (marks_.front() == nullptr) {
        return;
    }
    // In a narrow panel only the keys stay under the icons.
    int widest = 0;
    for (std::size_t index = 0; index < marks_.size(); ++index) {
        widest = std::max(widest, marks_[index]->fontMetrics().horizontalAdvance(QStringLiteral("0 ") + markName(kUserMarks[index])));
    }
    const int room = (width() - 28 - 5 * 6) / static_cast<int>(marks_.size());
    for (std::size_t index = 0; index < marks_.size(); ++index) {
        const QString key = QString::number(index + 1U);
        marks_[index]->setText(room > widest + 4 ? key + ' ' + markName(kUserMarks[index]) : key);
    }
}

void NotesPanel::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    updateMarkButtons();
}

void NotesPanel::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
        updateMarkButtons();
    }
}

}  // namespace tempo::gui
