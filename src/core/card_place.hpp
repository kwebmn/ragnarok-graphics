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
// A new character, the macros, a shop: the picture's middle; one larger than the picture from its corner
constexpr At middle(int w, int h, int targetW, int targetH) {
    return At{std::max(0, (targetW - w) / 2), std::max(0, (targetH - h) / 2)};
}
// 3.0.27-beta.82 (F197): the commands, a chat room, a shop set up: the middle across, the top where it was worked out -
// it stands still while the window's list grows and shrinks - and the whole of it inside the picture
constexpr At across(int w, int h, int targetW, int targetH, int top) {
    return At{std::max(0, (targetW - w) / 2), std::clamp(top, 0, std::max(0, targetH - h))};
}
// The top a window was opened with, kept while it is open: rows come and go, its buttons stay under the pointer
class Top {
public:
    void shut() { at_ = -1; }
    int of(int opened) { return at_ < 0 ? at_ = opened : at_; }

private:
    int at_ = -1;
};
// ... and one that has a corner of its own (the pet, the player's shop, a menu at the cursor): inside the picture whole
constexpr At inside(int x, int y, int w, int h, int targetW, int targetH) {
    return At{std::clamp(x, 0, std::max(0, targetW - w)), std::clamp(y, 0, std::max(0, targetH - h))};
}
// 3.0.27-beta.85: the `n`th (from 0) of several of a kind, the whispers' cards at the scale `s`: at the picture's left,
// each lower and to the right of the one before, the ninth where the first is
constexpr At cascade(int n, int w, int h, int targetW, int targetH, float s) {
    const int step = int(28 * s) * (n % 8);
    return inside(int(24 * s) + step, int(float(targetH) * 0.38f) + step, w, h, targetW, targetH);
}
// The settings: a third of what the window leaves free over it - the whole of it seen first, however large
constexpr At settings(int w, int h, int targetW, int targetH) {
    return At{std::max(0, (targetW - w) / 2), std::max(0, (targetH - h) / 3)};
}

}  // namespace uagfx::cardplace
