#include "gui/panels/move_list_panel.hpp"

#include <algorithm>

#include <QAction>
#include <QFrame>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QVBoxLayout>

#include "gui/analysis_text.hpp"
#include "gui/panels/eval_graph.hpp"
#include "gui/panels/move_text.hpp"
#include "gui/panels/practice_card.hpp"
#include "gui/practice.hpp"
#include "pgn/note.hpp"

namespace tempo::gui {
namespace {

/// Collects the moves of a game with the boxes between them.
class MoveTextBuilder {
public:
    MoveTextBuilder(const tempo::pgn::GameTree& game, int current, const GameReview& review,
        const std::map<int, MoveRating>& ratings)
        : game_(game), current_(current), review_(review), ratings_(ratings) {}

    std::vector<MoveBlock> build() {
        block_ = {};
        int node = tempo::pgn::GameTree::kStart;
        bool numbered = true;
        while (game_.node(node).ply < game_.gameLength()) {
            const std::vector<int>& children = game_.node(node).children;
            const int following = children.front();
            const int ply = game_.node(following).ply;
            addMove(following, numbered);
            numbered = false;
            const bool noted = isBad(review_.rating(ply));
            if (children.size() > 1U || noted || hasWords(following)) {
                finish();
                addWords(following);
                for (std::size_t index = 1; index < children.size(); ++index) {
                    addVariation(children[index]);
                }
                if (noted) {
                    addNote(ply);
                }
                numbered = true;
            }
            node = following;
        }
        finish();
        // What was tried after the last move of the game.
        for (const int tried : game_.node(node).children) {
            addVariation(tried);
        }
        return std::move(blocks_);
    }

    [[nodiscard]] const std::map<int, int>& variationStarts() const {
        return starts_;
    }

private:
    [[nodiscard]] QString words(int id) const {
        return QString::fromStdString(tempo::pgn::wordsOf(game_.node(id).comments));
    }

    [[nodiscard]] bool hasWords(int id) const {
        return !words(id).isEmpty();
    }

    /// What the user wrote about a move, in a box of its own.
    void addWords(int id) {
        if (hasWords(id)) {
            block_.kind = MoveBlock::Kind::Comment;
            block_.commentNode = id;
            block_.tokens.push_back({-1, words(id), MoveRating::None, {}});
            finish();
        }
    }

    [[nodiscard]] MoveRating ratingOf(int id) const {
        const auto& node = game_.node(id);
        for (const int nag : node.nags) {
            if (const MoveRating mark = ratingFromNag(nag); mark != MoveRating::None) {
                return mark;
            }
        }
        if (game_.inGame(id) && review_.rating(node.ply) != MoveRating::None) {
            return review_.rating(node.ply);
        }
        const auto found = ratings_.find(id);
        return found == ratings_.end() ? MoveRating::None : found->second;
    }

    void addWord(const QString& text) {
        block_.tokens.push_back({-1, text, MoveRating::None, {}});
    }

    void addMove(int id, bool numbered) {
        const auto& node = game_.node(id);
        const bool white = game_.node(node.parent).board.sideToMove() == tempo::core::Color::White;
        const int number = game_.node(node.parent).board.fullmoveNumber();
        if (white || numbered) {
            addWord(QString::number(number) + (white ? QStringLiteral(". ") : QStringLiteral("... ")));
        }
        const MoveRating rating = ratingOf(id);
        QStringList toolTip;
        if (rating != MoveRating::None) {
            toolTip.push_back(ratingName(rating));
        }
        if (game_.inGame(id) && review_.position(node.ply).has_value()) {
            toolTip.push_back(shortScore(review_.position(node.ply)->scoreForWhite));
        }
        block_.tokens.push_back({id, QString::fromStdString(node.san), rating, toolTip.join(QStringLiteral(", "))});
    }

    /// A variation in its box. Variations inside it stand in brackets.
    void addVariation(int start) {
        block_.kind = MoveBlock::Kind::Variation;
        addLine(start, start);
        finish();
    }

    void addLine(int id, int start) {
        addTried(id, true, start);
        bool numbered = false;
        while (!game_.node(id).children.empty()) {
            const std::vector<int>& children = game_.node(id).children;
            addTried(children.front(), numbered, start);
            numbered = false;
            for (std::size_t index = 1; index < children.size(); ++index) {
                addWord(QStringLiteral("("));
                addLine(children[index], start);
                addWord(QStringLiteral(")"));
                numbered = true;
            }
            id = children.front();
        }
    }

    void addTried(int id, bool numbered, int start) {
        starts_[id] = start;
        block_.active = block_.active || id == current_;
        addMove(id, numbered);
        if (hasWords(id)) {
            addWord(words(id));
        }
    }

    void addNote(int ply) {
        block_.kind = MoveBlock::Kind::Note;
        block_.notePly = ply;
        for (const QString& line : {review_.note(ply), review_.betterLine(ply)}) {
            block_.tokens.push_back({-1, line, review_.rating(ply), {}});
        }
        finish();
    }

    void finish() {
        if (!block_.tokens.empty()) {
            blocks_.push_back(std::move(block_));
        }
        block_ = {};
    }

    const tempo::pgn::GameTree& game_;
    int current_;
    const GameReview& review_;
    const std::map<int, MoveRating>& ratings_;
    MoveBlock block_;
    std::vector<MoveBlock> blocks_;
    std::map<int, int> starts_;
};

}  // namespace

MoveListPanel::MoveListPanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    emptyLabel_ = new QLabel("No moves yet. Make the first move on the board, or start a new game.", this);
    emptyLabel_->setProperty("tempoRole", "secondary");
    emptyLabel_->setWordWrap(true);
    emptyActionButton_ = new QPushButton("New Game", this);
    connect(emptyActionButton_, &QPushButton::clicked, this, &MoveListPanel::newGameRequested);
    layout->addWidget(emptyLabel_);
    layout->addWidget(emptyActionButton_, 0, Qt::AlignLeft);

    card_ = new QFrame(this);
    card_->setProperty("tempoRole", "card");
    auto* cardLayout = new QVBoxLayout(card_);
    cardLayout->setContentsMargins(4, 4, 4, 4);
    moveText_ = new MoveText(card_);
    moveText_->setFrameShape(QFrame::NoFrame);
    cardLayout->addWidget(moveText_);
    layout->addWidget(card_, 1);
    connect(moveText_, &MoveText::moveClicked, this, &MoveListPanel::nodeSelected);
    connect(moveText_, &MoveText::noteClicked, this, [this](int ply) { emit plySelected(ply - 1); });
    connect(moveText_, &MoveText::backClicked, this, &MoveListPanel::backToGameRequested);
    connect(moveText_, &MoveText::menuRequested, this, &MoveListPanel::showMenu);

    practiceCard_ = new PracticeCard(this);
    practiceCard_->hide();
    layout->addWidget(practiceCard_, 1);
    graph_ = new EvalGraph(this);
    layout->addWidget(graph_);
    connect(graph_, &EvalGraph::plySelected, this, &MoveListPanel::plySelected);
    starter_ = new ReviewStarter(this);
    layout->addWidget(starter_);
    connect(starter_, &ReviewStarter::reviewRequested, this, &MoveListPanel::reviewRequested);
    connect(starter_, &ReviewStarter::reviewStopped, this, &MoveListPanel::reviewStopped);
    layout->addStretch(0);
    setGame(tempo::pgn::GameTree(), tempo::pgn::GameTree::kStart, {}, {}, false);
}

void MoveListPanel::setGame(const tempo::pgn::GameTree& game, int node, const GameReview& review,
    const ReviewProgress& progress, bool offer, const std::map<int, MoveRating>& ratings) {
    MoveTextBuilder builder(game, node, review, ratings);
    moveText_->setBlocks(builder.build(), node);
    variationStarts_ = builder.variationStarts();
    graph_->setReview(review);
    graph_->setVisible(!review.isEmpty());
    graph_->setCurrentPly(game.node(game.gameNodeBefore(node)).ply);
    starter_->setProgress(progress, offer);
    const bool empty = game.node(tempo::pgn::GameTree::kStart).children.empty();
    emptyLabel_->setVisible(empty);
    emptyActionButton_->setVisible(empty);
    card_->setVisible(!empty);
}

void MoveListPanel::setGameChangeable(bool changeable) {
    changeable_ = changeable;
}

void MoveListPanel::showMenu(int node, const QPoint& position) {
    const auto start = variationStarts_.find(node);
    if (start == variationStarts_.end()) {
        return;
    }
    QMenu menu(this);
    const QAction* promote = changeable_ ? menu.addAction(QStringLiteral("Make Main Line")) : nullptr;
    const QAction* removeAfter = nullptr;
    if (node != start->second) {
        removeAfter = menu.addAction(QStringLiteral("Delete From This Move"));
    }
    const QAction* removeAll = menu.addAction(QStringLiteral("Delete Variation"));
    const int first = start->second;
    const QAction* chosen = menu.exec(position);
    if (chosen == nullptr) {
        return;
    }
    if (chosen == promote) {
        emit promotionRequested(node);
    } else if (chosen == removeAfter) {
        emit removalRequested(node);
    } else if (chosen == removeAll) {
        emit removalRequested(first);
    }
}

void MoveListPanel::setPractice(const Practice* practice) {
    if (practice == nullptr) {
        practiceCard_->hide();
        return;
    }
    card_->hide();
    graph_->hide();
    practiceCard_->setPractice(*practice);
}

PracticeCard* MoveListPanel::practiceCard() const {
    return practiceCard_;
}

}  // namespace tempo::gui
