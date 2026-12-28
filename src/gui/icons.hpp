#pragma once

#include <cstdint>

#include <QColor>
#include <QIcon>

namespace tempo::gui {

enum class UiIcon : std::uint8_t {
    NewGame,
    Tournament,
    Engine,
    Analyse,
    Stop,
    Resign,
    Flip,
    Preferences,
    First,
    Previous,
    Next,
    Last,
    Database
};

/// One of Tempo's own line drawings in the given colours, sharp at every screen scale.
[[nodiscard]] QIcon uiIcon(UiIcon icon, const QColor& color, const QColor& disabledColor);

}  // namespace tempo::gui
