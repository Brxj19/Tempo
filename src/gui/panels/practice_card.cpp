#include "gui/panels/practice_card.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include "gui/practice.hpp"

namespace tempo::gui {

PracticeCard::PracticeCard(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);
    title_ = new QLabel(this);
    title_->setProperty("tempoRole", "heading");
    text_ = new QLabel(this);
    text_->setWordWrap(true);
    text_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    text_->setAccessibleName(QStringLiteral("Question"));
    layout->addWidget(title_);
    // Room for a question and an answer, so that the buttons stay in one place.
    text_->setMinimumHeight(text_->fontMetrics().lineSpacing() * 5);
    layout->addWidget(text_);

    auto* buttons = new QHBoxLayout;
    const auto add = [&](const QString& name, void (PracticeCard::*signal)()) {
        auto* button = new QPushButton(name, this);
        buttons->addWidget(button);
        connect(button, &QPushButton::clicked, this, signal);
        return button;
    };
    hint_ = add(QStringLiteral("Hint"), &PracticeCard::hintRequested);
    answer_ = add(QStringLiteral("Show Answer"), &PracticeCard::answerRequested);
    next_ = add(QStringLiteral("Next"), &PracticeCard::nextRequested);
    buttons->addStretch(1);
    close_ = add(QStringLiteral("Close"), &PracticeCard::closeRequested);
    layout->addLayout(buttons);
    layout->addStretch(1);
}

void PracticeCard::setPractice(const Practice& practice) {
    title_->setText(practice.title());
    text_->setText(practice.text());
    const bool asking = practice.step() == Practice::Step::Asking;
    const bool checking = practice.step() == Practice::Step::Checking;
    // The buttons keep their places while the engine checks a move.
    hint_->setVisible(asking || checking);
    answer_->setVisible(asking || checking);
    hint_->setEnabled(asking);
    answer_->setEnabled(asking);
    next_->setVisible(practice.hasNext());
    next_->setEnabled(!checking);
    next_->setText(asking || checking ? QStringLiteral("Skip") : QStringLiteral("Next"));
    setVisible(true);
}

}  // namespace tempo::gui
