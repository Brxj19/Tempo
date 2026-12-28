#pragma once

#include <optional>

#include <QWidget>

#include "pgn/opening_names.hpp"

namespace tempo::gui {

/// The opening on two lines: its code and family, and the variation below. It keeps its height while the names
/// change, so the moves under it stay in their place.
class OpeningLabel : public QWidget {
    Q_OBJECT

public:
    explicit OpeningLabel(QWidget* parent = nullptr);

    /// A narrow panel has the name of the opening above its variation.
    void setTwoLines(bool twoLines);
    void setOpening(const std::optional<tempo::pgn::OpeningName>& opening);
    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    [[nodiscard]] QFont familyFont() const;

    bool twoLines_ = true;
    QString eco_;
    QString family_;
    QString variation_;
};

}  // namespace tempo::gui
