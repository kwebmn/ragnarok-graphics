#pragma once
#include <algorithm>
#include <cmath>

namespace uagfx::cardshift {

// How far a card stands from the place its layout gives it, in the target's pixels (win/card_drag moves it by the
// pointer) - kept while the game runs
struct Shift {
    float offX = 0, offY = 0, grabX = 0, grabY = 0;

    void grab(float x, float y) { grabX = x - offX, grabY = y - offY; }
    void follow(float x, float y) { offX = x - grabX, offY = y - grabY; }
    // 3.0.27-beta.82 (F198): the window pulled by its corner: its left top corner stays where it was drawn last - what
    // the new size moves its place (x, y) by goes into the shift. One in the middle by its own size grew both ways, its
    // corner left behind by the pointer
    void keep(int x, int y) {
        if (placed_) offX = float(atX_ - x), offY = float(atY_ - y);
    }
    // The layout's x and y moved by it: inside the screen, a `hand` of the card's width at least
    void apply(int& x, int& y, int w, int targetW, int targetH, float hand) {
        const float bx = float(x), by = float(y);
        offX = std::clamp(offX, hand - bx - float(w), float(targetW) - hand - bx);
        offY = std::clamp(offY, -by, float(targetH) - hand - by);
        atX_ = x = int(std::lround(bx + offX));
        atY_ = y = int(std::lround(by + offY));
        placed_ = true;
    }

private:
    int atX_ = 0, atY_ = 0;  // where it stood last
    bool placed_ = false;
};

}  // namespace uagfx::cardshift
