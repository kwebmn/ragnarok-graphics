#pragma once
#include <vector>

#include "core/window_panel.hpp"

namespace uagfx::panel {

// 3.0.29-beta.58 (the audit 31.12, task 16): a window whose document lays out everything itself - all its core keeps of
// that is where each part of it is on the screen, the upper ones first. `Hit`: the window's own - its part, its index
template <class Hit>
struct Spots : Standing {
    struct Spot {
        Hit hit;
        Box box;
    };
    std::vector<Spot> spots;
};

// What is at a point of it (its own pixels): the first part there, else `ground`; nothing past its glass
template <class Hit>
Hit hitAt(const Spots<Hit>& at, float x, float y, const Hit& ground) {
    if (!at.glass.contains(x, y)) return {};
    for (const auto& s : at.spots)
        if (s.box.contains(x, y)) return s.hit;
    return ground;
}

template <class Hit>
Box spotOf(const Spots<Hit>& at, const Hit& hit) {  // 0 wide: not on the screen
    for (const auto& s : at.spots)
        if (s.hit == hit) return s.box;
    return {};
}

}  // namespace uagfx::panel
