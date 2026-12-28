#pragma once

#include <algorithm>
#include <vector>

#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QEvent>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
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

/// One line under the window title that says what the dialog is for.
inline QLabel* createDialogIntro(const QString& text, QWidget* parent) {
    auto* label = new QLabel(text, parent);
    label->setWordWrap(true);
    label->setProperty("tempoRole", "secondary");
    return label;
}

/// Labels stand at the middle of the field they belong to.
inline void alignFormLabels(QWidget* root) {
    for (auto* group : root->findChildren<QGroupBox*>()) {
        if (group->layout() != nullptr) {
            group->layout()->setContentsMargins(0, 4, 0, 4);
        }
    }

    // The fields of all groups start at the same place.
    int labelWidth = 0;
    std::vector<QWidget*> labels;
    for (auto* form : root->findChildren<QFormLayout*>()) {
        form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        form->setHorizontalSpacing(16);
        form->setVerticalSpacing(8);
        for (int row = 0; row < form->rowCount(); ++row) {
            const QLayoutItem* label = form->itemAt(row, QFormLayout::LabelRole);
            const QLayoutItem* field = form->itemAt(row, QFormLayout::FieldRole);
            if (label == nullptr || label->widget() == nullptr || field == nullptr) {
                continue;
            }
            constexpr int kTallestField = 48;
            label->widget()->setMinimumHeight(std::min(field->sizeHint().height(), kTallestField));
            labelWidth = std::max(labelWidth, label->sizeHint().width());
            labels.push_back(label->widget());
        }
    }
    for (QWidget* label : labels) {
        label->setMinimumWidth(labelWidth);
    }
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

/// Keeps a scroll through a long dialog from changing the lists and numbers under the pointer.
class WheelGuard : public QObject {
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (event->type() != QEvent::Wheel) {
            return QObject::eventFilter(watched, event);
        }
        // Ignored here, the event goes on to the scroll area.
        event->ignore();
        return true;
    }
};

inline void polishDialogControls(QWidget* root) {
    auto* wheelGuard = new WheelGuard(root);
    for (auto* spinBox : root->findChildren<QAbstractSpinBox*>()) {
        spinBox->installEventFilter(wheelGuard);
        spinBox->setMaximumWidth(140);
    }
    for (auto* comboBox : root->findChildren<QComboBox*>()) {
        comboBox->installEventFilter(wheelGuard);
        comboBox->setMaxVisibleItems(10);
        comboBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        comboBox->setMinimumContentsLength(std::max(comboBox->minimumContentsLength(), 18));
        comboBox->setMinimumWidth(std::max(comboBox->minimumWidth(), 180));
        comboBox->view()->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        comboBox->view()->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        comboBox->view()->setTextElideMode(Qt::ElideMiddle);
    }

    for (auto* lineEdit : root->findChildren<QLineEdit*>()) {
        // Number fields have a line edit of their own, which needs neither.
        if (qobject_cast<QAbstractSpinBox*>(lineEdit->parentWidget()) != nullptr) {
            continue;
        }
        lineEdit->setMinimumWidth(std::max(lineEdit->minimumWidth(), 220));
        lineEdit->setClearButtonEnabled(true);
    }
    alignFormLabels(root);
}

/// For a label with a text of any length, such as an error or a path: it wraps, and never makes its window wider.
inline void keepInWindow(QLabel* label) {
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
    QSizePolicy policy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    policy.setHeightForWidth(true);
    label->setSizePolicy(policy);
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
