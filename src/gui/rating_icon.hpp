#pragma once

#include <QColor>
#include <QIcon>
#include <QRectF>

#include "gui/move_rating.hpp"

class QPainter;

namespace tempo::gui {

/// The colour of a rating, the same in the light and the dark theme.
[[nodiscard]] QColor ratingColor(MoveRating rating);
/// The colour for words, which have to stand out on the background of the theme.
[[nodiscard]] QColor ratingTextColor(MoveRating rating);
/// A round badge with the sign of the rating.
void drawRatingIcon(QPainter& painter, const QRectF& area, MoveRating rating);
[[nodiscard]] QPixmap ratingPixmap(MoveRating rating, int side, double devicePixelRatio);

}  // namespace tempo::gui
