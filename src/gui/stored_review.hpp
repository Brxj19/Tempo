#pragma once

#include <QByteArray>

#include "gui/game_tab.hpp"

namespace tempo::gui {

/// What an engine found in a game, as text for the database: the review of the game, once it is complete, and the
/// values of the variations. Nothing when there is neither.
[[nodiscard]] QByteArray storedReview(const GameTab& tab);

/// Puts it back into a tab that shows the same game.
void restoreReview(GameTab& tab, const QByteArray& stored);

}  // namespace tempo::gui
