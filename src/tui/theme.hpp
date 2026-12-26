// The colors of the terminal app.
#pragma once

#include "tui/terminal.hpp"

namespace tempo::tui {

struct Theme {
    const char* name;
    Color bar, side, stage, card, popup, field, picked;
    Color text, soft, faint, line;
    Color accent, onAccent, green, red, yellow, cyan;
    Color lightSquare, darkSquare, whitePiece, blackPiece;
};

constexpr Theme kThemes[] = {
    {"Tokyo Night", rgb(0x13141c), rgb(0x16161e), rgb(0x1a1b26), rgb(0x24283b), rgb(0x1f2335), rgb(0x13141c),
        rgb(0x33395a), rgb(0xc0caf5), rgb(0x9099bf), rgb(0x5d668c), rgb(0x2c3047), rgb(0x7aa2f7),
        rgb(0x13141c), rgb(0x9ece6a), rgb(0xf7768e), rgb(0xe0af68), rgb(0x7dcfff), rgb(0x8d9cc9),
        rgb(0x59689c), rgb(0xffffff), rgb(0x0c0d14)},
    {"Catppuccin Mocha", rgb(0x11111b), rgb(0x181825), rgb(0x1e1e2e), rgb(0x313244), rgb(0x24243a),
        rgb(0x11111b), rgb(0x45475a), rgb(0xcdd6f4), rgb(0xa6adc8), rgb(0x6c7086), rgb(0x313244),
        rgb(0xcba6f7), rgb(0x11111b), rgb(0xa6e3a1), rgb(0xf38ba8), rgb(0xf9e2af), rgb(0x89dceb),
        rgb(0xb4a3cc), rgb(0x7a6a96), rgb(0xffffff), rgb(0x11111b)},
    {"Walnut", rgb(0x17120e), rgb(0x1d1712), rgb(0x231c16), rgb(0x35291f), rgb(0x2b221a), rgb(0x17120e),
        rgb(0x4a3829), rgb(0xeadfce), rgb(0xb9a78f), rgb(0x7f6f5c), rgb(0x3a2d22), rgb(0xe0a458),
        rgb(0x17120e), rgb(0xa3be6c), rgb(0xe5735c), rgb(0xe9c46a), rgb(0x8ecae6), rgb(0xd9b98c),
        rgb(0x9c6f47), rgb(0xffffff), rgb(0x120c08)},
};

}  // namespace tempo::tui
