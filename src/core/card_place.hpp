#pragma once
#include <algorithm>

namespace uagfx::cardplace {

// 3.0.27-beta.81 (F195): where a card of w x h stands on a picture of targetW x targetH, by its own size as laid out
struct At {
    int x = 0, y = 0;
};
// A message, a choice, a question, the servers, a tip: the middle across, their own middle a third of the way down
constexpr At box(int w, int h, int targetW, int targetH) {
    return At{(targetW - w) / 2, std::max(0, targetH / 3 - h / 2)};
}
// A new character: the picture's middle
constexpr At middle(int w, int h, int targetW, int targetH) { return At{(targetW - w) / 2, (targetH - h) / 2}; }
// The settings: a third of what the window leaves free over it - the whole of it seen first, however large
constexpr At settings(int w, int h, int targetW, int targetH) {
    return At{std::max(0, (targetW - w) / 2), std::max(0, (targetH - h) / 3)};
}

}  // namespace uagfx::cardplace
