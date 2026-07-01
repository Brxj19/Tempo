#pragma once

#include <functional>

namespace ftxui {

class ScreenInteractive {
public:
    static ScreenInteractive Fullscreen() {
        return {};
    }

    template <typename Component>
    void Loop(Component component) {
        component();
    }

    void Exit() {}
};

template <typename Fn>
Fn Renderer(Fn fn) {
    return fn;
}

}  // namespace ftxui
