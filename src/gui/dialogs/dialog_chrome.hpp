#pragma once

#include <algorithm>

#include <QAbstractItemView>
#include <QComboBox>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QWidget>
#include <QDialog>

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

inline QScrollArea* createDialogScrollArea(QWidget* content, QWidget* parent) {
    auto* scrollArea = new QScrollArea(parent);
    scrollArea->setWidget(content);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    return scrollArea;
}

inline void polishDialogControls(QWidget* root) {
    for (auto* comboBox : root->findChildren<QComboBox*>()) {
        comboBox->setMaxVisibleItems(10);
        comboBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        comboBox->setMinimumContentsLength(std::max(comboBox->minimumContentsLength(), 18));
        comboBox->setMinimumWidth(std::max(comboBox->minimumWidth(), 180));
        comboBox->view()->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        comboBox->view()->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        comboBox->view()->setTextElideMode(Qt::ElideMiddle);
    }

    for (auto* lineEdit : root->findChildren<QLineEdit*>()) {
        lineEdit->setMinimumWidth(std::max(lineEdit->minimumWidth(), 220));
        lineEdit->setClearButtonEnabled(true);
    }
}

inline void fitDialogToScreen(QDialog* dialog, const QSize& preferredSize) {
    dialog->setSizeGripEnabled(true);
    QScreen* screen = dialog->screen();
    if (screen == nullptr) {
        screen = QGuiApplication::primaryScreen();
    }
    if (screen == nullptr) {
        dialog->resize(preferredSize);
        return;
    }

    const QRect available = screen->availableGeometry();
    const QSize maximumSize(
        std::max(420, static_cast<int>(available.width() * 0.92)),
        std::max(360, static_cast<int>(available.height() * 0.88)));
    dialog->setMaximumSize(maximumSize);
    dialog->resize(
        std::min(preferredSize.width(), maximumSize.width()),
        std::min(preferredSize.height(), maximumSize.height()));
}

}  // namespace tempo::gui
