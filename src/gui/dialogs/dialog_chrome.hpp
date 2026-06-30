#pragma once

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

namespace tempo::gui {

inline QWidget* createDialogHeader(
    const QString& title,
    const QString& subtitle,
    QWidget* parent) {
    auto* wrapper = new QFrame(parent);
    wrapper->setProperty("tempoRole", "panel");

    auto* layout = new QVBoxLayout(wrapper);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->setSpacing(4);

    auto* titleLabel = new QLabel(title, wrapper);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSizeF(titleFont.pointSizeF() + 3.0);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);

    auto* subtitleLabel = new QLabel(subtitle, wrapper);
    subtitleLabel->setWordWrap(true);
    subtitleLabel->setProperty("tempoRole", "secondary");

    layout->addWidget(titleLabel);
    layout->addWidget(subtitleLabel);
    return wrapper;
}

inline QHBoxLayout* createDialogButtonRow(
    QPushButton* secondaryButton,
    QPushButton* primaryButton) {
    auto* layout = new QHBoxLayout;
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addStretch(1);
    if (secondaryButton != nullptr) {
        layout->addWidget(secondaryButton);
    }
    if (primaryButton != nullptr) {
        primaryButton->setDefault(true);
        layout->addWidget(primaryButton);
    }
    return layout;
}

}  // namespace tempo::gui
