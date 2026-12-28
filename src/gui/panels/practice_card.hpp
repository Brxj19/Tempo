#pragma once

#include <QWidget>

class QLabel;
class QPushButton;

namespace tempo::gui {

class Practice;

/// The question about one mistake, with its buttons. It takes the place of the move list, which would
/// give the answer away.
class PracticeCard : public QWidget {
    Q_OBJECT

public:
    explicit PracticeCard(QWidget* parent = nullptr);

    void setPractice(const Practice& practice);

signals:
    void hintRequested();
    void answerRequested();
    void nextRequested();
    void closeRequested();

private:
    QLabel* title_ = nullptr;
    QLabel* text_ = nullptr;
    QPushButton* hint_ = nullptr;
    QPushButton* answer_ = nullptr;
    QPushButton* next_ = nullptr;
    QPushButton* close_ = nullptr;
};

}  // namespace tempo::gui
