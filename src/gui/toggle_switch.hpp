#pragma once

#include <QAbstractButton>

namespace tempo::gui {

/// An on/off switch. Its text is only for screen readers.
class ToggleSwitch : public QAbstractButton {
    Q_OBJECT

public:
    explicit ToggleSwitch(QWidget* parent = nullptr);
    [[nodiscard]] QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
};

}  // namespace tempo::gui
