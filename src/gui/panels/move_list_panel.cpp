#include "gui/panels/move_list_panel.hpp"

#include <algorithm>

#include <QAction>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

#include "gui/analysis_text.hpp"
#include "gui/panels/eval_graph.hpp"
#include "gui/panels/move_text.hpp"
#include "gui/panels/opening_label.hpp"
#include "gui/panels/practice_card.hpp"
#include "gui/practice.hpp"
#include "gui/style_manager.hpp"

namespace tempo::gui {
namespace {

/// Collects the moves of a game with the boxes between them.
class MoveTextBuilder {
public:
    MoveTextBuilder(const tempo::pgn::GameTree& game, int current, const GameReview& review)
        : game_(game), current_(current), review_(review) {}

    std::vector<MoveBlock> build() {
        block_ = {};
        int node = tempo::pgn::GameTree::kStart;
        bool numbered = true;
        while (game_.node(node).ply < game_.gameLength()) {
            const std::vector<int>& children = game_.node(node).children;
            const int following = children.front();
            const int ply = game_.node(following).ply;
            addMove(following, numbered, review_.verdict(ply));
            numbered = false;
            const bool noted = review_.verdict(ply) != MoveVerdict::Fine;
            if (children.size() > 1U || noted) {
                finish();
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
    void addWord(const QString& text) {
        block_.tokens.push_back({-1, text, MoveVerdict::Fine, {}});
    }

    void addMove(int id, bool numbered, MoveVerdict verdict) {
        const auto& node = game_.node(id);
        const bool white = game_.node(node.parent).board.sideToMove() == tempo::core::Color::White;
        const int number = game_.node(node.parent).board.fullmoveNumber();
        if (white || numbered) {
            addWord(QString::number(number) + (white ? QStringLiteral(". ") : QStringLiteral("... ")));
        }
        QString score;
        if (game_.inGame(id) && review_.position(node.ply).has_value()) {
            score = shortScore(review_.position(node.ply)->scoreForWhite);
        }
        block_.tokens.push_back({id, QString::fromStdString(node.san) + verdictMark(verdict), verdict, score});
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
        addMove(id, numbered, MoveVerdict::Fine);
    }

    void addNote(int ply) {
        block_.kind = MoveBlock::Kind::Note;
        block_.notePly = ply;
        for (const QString& line : {review_.note(ply), review_.betterLine(ply)}) {
            block_.tokens.push_back({-1, line, review_.verdict(ply), {}});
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
    MoveBlock block_;
    std::vector<MoveBlock> blocks_;
    std::map<int, int> starts_;
};

}  // namespace

MoveListPanel::MoveListPanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 8, 10, 8);
    layout->setSpacing(8);

    emptyLabel_ = new QLabel("No moves yet. Make the first move on the board, or start a new game.", this);
    emptyLabel_->setProperty("tempoRole", "secondary");
    emptyLabel_->setWordWrap(true);
    emptyActionButton_ = new QPushButton("New Game", this);
    connect(emptyActionButton_, &QPushButton::clicked, this, &MoveListPanel::newGameRequested);
    layout->addWidget(emptyLabel_);
    layout->addWidget(emptyActionButton_, 0, Qt::AlignLeft);

    openingLabel_ = new OpeningLabel(this);
    openingLabel_->hide();
    layout->addWidget(openingLabel_);

    moveText_ = new MoveText(this);
    layout->addWidget(moveText_, 1);
    connect(moveText_, &MoveText::moveClicked, this, &MoveListPanel::nodeSelected);
    connect(moveText_, &MoveText::noteClicked, this, [this](int ply) { emit plySelected(ply - 1); });
    connect(moveText_, &MoveText::backClicked, this, &MoveListPanel::backToGameRequested);
    connect(moveText_, &MoveText::menuRequested, this, &MoveListPanel::showMenu);

    reviewWidget_ = new QWidget(this);
    auto* reviewLayout = new QVBoxLayout(reviewWidget_);
    reviewLayout->setContentsMargins(0, 0, 0, 0);
    graph_ = new EvalGraph(reviewWidget_);
    whiteSummary_ = new QLabel(reviewWidget_);
    whiteSummary_->setAccessibleName(QStringLiteral("How White played"));
    blackSummary_ = new QLabel(reviewWidget_);
    blackSummary_->setAccessibleName(QStringLiteral("How Black played"));
    reviewLayout->setSpacing(4);
    reviewLayout->addWidget(graph_);
    const auto addPlayer = [&](QLabel* summary, tempo::core::Color side) {
        summary->setWordWrap(true);
        auto* button = new QPushButton(QStringLiteral("Learn"), reviewWidget_);
        button->setToolTip(QStringLiteral("Go through these mistakes and find better moves"));
        button->setAccessibleName(side == tempo::core::Color::White
            ? QStringLiteral("Learn from White's mistakes")
            : QStringLiteral("Learn from Black's mistakes"));
        connect(button, &QPushButton::clicked, this, [this, side]() { emit practiceRequested(side); });
        auto* line = new QHBoxLayout;
        line->addWidget(summary, 1);
        line->addWidget(button);
        reviewLayout->addLayout(line);
        return button;
    };
    whitePractice_ = addPlayer(whiteSummary_, tempo::core::Color::White);
    blackPractice_ = addPlayer(blackSummary_, tempo::core::Color::Black);
    layout->addWidget(reviewWidget_);
    connect(graph_, &EvalGraph::plySelected, this, &MoveListPanel::plySelected);

    practiceCard_ = new PracticeCard(this);
    practiceCard_->hide();
    layout->addWidget(practiceCard_, 1);

    reviewButton_ = new QPushButton(QStringLiteral("Review Game"), this);
    reviewButton_->setToolTip(QStringLiteral("Let the engine check every move and mark the mistakes"));
    layout->addWidget(reviewButton_, 0, Qt::AlignLeft);
    connect(reviewButton_, &QPushButton::clicked, this, &MoveListPanel::reviewRequested);
    progressWidget_ = new QWidget(this);
    auto* progressLayout = new QHBoxLayout(progressWidget_);
    progressLayout->setContentsMargins(0, 0, 0, 0);
    progressLabel_ = new QLabel(progressWidget_);
    progressLabel_->setProperty("tempoRole", "secondary");
    auto* stopButton = new QPushButton(QStringLiteral("Stop"), progressWidget_);
    progressLayout->addWidget(progressLabel_, 1);
    progressLayout->addWidget(stopButton);
    layout->addWidget(progressWidget_);
    connect(stopButton, &QPushButton::clicked, this, &MoveListPanel::reviewStopped);
    layout->addStretch(0);
    navigationLayout_ = new QHBoxLayout;
    navigationLayout_->setSpacing(4);
    layout->addLayout(navigationLayout_);

    updateReviewWidgets(false, false);
    updateEmptyState(true);
}

void MoveListPanel::setNavigationActions(const QList<QAction*>& actions) {
    for (QAction* action : actions) {
        auto* button = new QToolButton(this);
        button->setDefaultAction(action);
        button->setToolButtonStyle(Qt::ToolButtonIconOnly);
        button->setIconSize(QSize(20, 20));
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        button->setFocusPolicy(Qt::TabFocus);
        navigationLayout_->addWidget(button);
    }
}

void MoveListPanel::setGame(
    const tempo::pgn::GameTree& game, int node, const GameReview& review, bool running, bool offer) {
    review_ = review;
    MoveTextBuilder builder(game, node, review_);
    moveText_->setBlocks(builder.build(), node);
    variationStarts_ = builder.variationStarts();
    openingLabel_->setOpening(game.opening(node));
    updateReviewWidgets(running, offer);
    graph_->setCurrentPly(game.node(game.gameNodeBefore(node)).ply);
    updateEmptyState(game.node(tempo::pgn::GameTree::kStart).children.empty());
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
    openingLabel_->hide();
    moveText_->hide();
    reviewWidget_->hide();
    practiceCard_->setPractice(*practice);
}

PracticeCard* MoveListPanel::practiceCard() const {
    return practiceCard_;
}

void MoveListPanel::updateReviewWidgets(bool running, bool offer) {
    reviewButton_->setVisible(offer && !running);
    progressWidget_->setVisible(running);
    progressLabel_->setText(QStringLiteral("Checking the moves: %1 of %2")
        .arg(review_.checkedPositions()).arg(review_.moves().size() + 1));
    reviewWidget_->setVisible(!review_.isEmpty());
    graph_->setReview(review_);
    whitePractice_->setVisible(!running && !Practice::mistakes(review_, tempo::core::Color::White).empty());
    blackPractice_->setVisible(!running && !Practice::mistakes(review_, tempo::core::Color::Black).empty());
    whiteSummary_->setText(playerSummary(tempo::core::Color::White));
    blackSummary_->setText(playerSummary(tempo::core::Color::Black));
}

QString MoveListPanel::playerSummary(tempo::core::Color color) const {
    const PlayerReview player = review_.player(color);
    QStringList parts;
    if (player.accuracy.has_value()) {
        parts.push_back(QStringLiteral("%1% accuracy").arg(qRound(*player.accuracy)));
    }
    const auto addCount = [&](int number, const QString& one, const QString& many, MoveVerdict verdict) {
        if (number > 0) {
            parts.push_back(QStringLiteral("<span style='color:%1'>%2 %3</span>")
                .arg(verdictColor(verdict).name()).arg(number).arg(number == 1 ? one : many));
        }
    };
    addCount(player.inaccuracies, "inaccuracy", "inaccuracies", MoveVerdict::Inaccuracy);
    addCount(player.mistakes, "mistake", "mistakes", MoveVerdict::Mistake);
    addCount(player.blunders, "blunder", "blunders", MoveVerdict::Blunder);
    return QStringLiteral("<b>%1</b>&nbsp;&nbsp;%2")
        .arg(color == tempo::core::Color::White ? QStringLiteral("White") : QStringLiteral("Black"),
             parts.join(QStringLiteral("  \u00b7  ")));
}

void MoveListPanel::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);
    // The colours of the numbers belong to the theme.
    if (event->type() == QEvent::PaletteChange && !review_.isEmpty()) {
        whiteSummary_->setText(playerSummary(tempo::core::Color::White));
        blackSummary_->setText(playerSummary(tempo::core::Color::Black));
    }
}

void MoveListPanel::updateEmptyState(bool empty) {
    emptyLabel_->setVisible(empty);
    emptyActionButton_->setVisible(empty);
    openingLabel_->setVisible(!empty);
    moveText_->setVisible(!empty);
}

}  // namespace tempo::gui
