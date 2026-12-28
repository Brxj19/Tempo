#include "gui/panels/analysis_panel.hpp"

#include <QAction>
#include <QFrame>
#include <QHBoxLayout>
#include <QStackedWidget>
#include <QTabBar>
#include <QToolButton>
#include <QVBoxLayout>

#include "gui/panels/engine_output_panel.hpp"
#include "gui/panels/move_list_panel.hpp"
#include "gui/panels/notes_panel.hpp"
#include "gui/panels/opening_label.hpp"
#include "gui/panels/openings_panel.hpp"
#include "gui/panels/review_panel.hpp"

namespace tempo::gui {

AnalysisPanel::AnalysisPanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(8);
    opening_ = new OpeningLabel(this);
    opening_->setTwoLines(false);
    layout->addWidget(opening_);

    tabs_ = new QTabBar(this);
    tabs_->setObjectName(QStringLiteral("analysis_tabs"));
    tabs_->setAccessibleName(QStringLiteral("Analysis tabs"));
    tabs_->setDrawBase(false);
    tabs_->setExpanding(false);
    tabs_->setUsesScrollButtons(false);
    tabs_->setFocusPolicy(Qt::TabFocus);
    tabsLine_ = new QFrame(this);
    tabsLine_->setObjectName(QStringLiteral("analysis_tabs_line"));
    tabsLine_->setFixedHeight(1);
    auto* tabsLayout = new QVBoxLayout;
    tabsLayout->setSpacing(0);
    tabsLayout->addWidget(tabs_);
    tabsLayout->addWidget(tabsLine_);
    layout->addLayout(tabsLayout);

    pages_ = new QStackedWidget(this);
    layout->addWidget(pages_, 1);
    auto* game = new QWidget(pages_);
    gameLayout_ = new QVBoxLayout(game);
    gameLayout_->setContentsMargins(0, 0, 0, 0);
    gameLayout_->setSpacing(8);
    engine_ = new EngineOutputPanel(game);
    moves_ = new MoveListPanel(game);
    review_ = new ReviewPanel(pages_);
    openings_ = new OpeningsPanel(pages_);
    notes_ = new NotesPanel(pages_);
    const auto add = [&](const QString& name, QWidget* page) {
        tabs_->addTab(name);
        pages_->addWidget(page);
    };
    add(QStringLiteral("Analysis"), game);
    add(QStringLiteral("Review"), review_);
    add(QStringLiteral("Openings"), openings_);
    add(QStringLiteral("Notes"), notes_);
    connect(tabs_, &QTabBar::currentChanged, this, [this](int index) {
        pages_->setCurrentIndex(index);
        emit tabChanged();
    });

    navigation_ = new QHBoxLayout;
    navigation_->setSpacing(6);
    layout->addLayout(navigation_);
    arrangeGamePage();
}

EngineOutputPanel* AnalysisPanel::engine() const {
    return engine_;
}

MoveListPanel* AnalysisPanel::moves() const {
    return moves_;
}

ReviewPanel* AnalysisPanel::review() const {
    return review_;
}

OpeningsPanel* AnalysisPanel::openings() const {
    return openings_;
}

NotesPanel* AnalysisPanel::notes() const {
    return notes_;
}

void AnalysisPanel::setNavigationActions(const QList<QAction*>& actions) {
    for (QAction* action : actions) {
        auto* button = new QToolButton(this);
        button->setObjectName(QStringLiteral("navigation_button"));
        button->setDefaultAction(action);
        button->setToolButtonStyle(Qt::ToolButtonIconOnly);
        button->setIconSize(QSize(20, 20));
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        button->setFocusPolicy(Qt::TabFocus);
        navigation_->addWidget(button);
    }
}

void AnalysisPanel::setGame(const tempo::pgn::GameTree& game, int node) {
    opening_->setOpening(game.opening(node));
    opening_->setVisible(!game.node(tempo::pgn::GameTree::kStart).children.empty());
}

void AnalysisPanel::setPlaying(bool playing) {
    if (playing_ == playing) {
        return;
    }
    playing_ = playing;
    if (playing) {
        showTab(Tab::Analysis);
    }
    tabs_->setVisible(!playing);
    tabsLine_->setVisible(!playing);
    opening_->setTwoLines(playing);
    arrangeGamePage();
}

bool AnalysisPanel::isPlaying() const {
    return playing_;
}

void AnalysisPanel::showTab(Tab tab) {
    tabs_->setCurrentIndex(static_cast<int>(tab));
}

AnalysisPanel::Tab AnalysisPanel::currentTab() const {
    return static_cast<Tab>(tabs_->currentIndex());
}

void AnalysisPanel::arrangeGamePage() {
    // The moves matter most in a game, and the engine does in an analysis.
    gameLayout_->removeWidget(engine_);
    gameLayout_->removeWidget(moves_);
    if (playing_) {
        gameLayout_->addWidget(moves_, 1);
        gameLayout_->addWidget(engine_);
    } else {
        gameLayout_->addWidget(engine_);
        gameLayout_->addWidget(moves_, 1);
    }
}

}  // namespace tempo::gui
