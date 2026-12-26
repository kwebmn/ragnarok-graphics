#pragma once
#include <windows.h>

#include "core/card_shift.hpp"
#include "win/game_camera.hpp"
#include "win/held_button.hpp"

namespace uagfx::win {

// 3.0.11-beta.270 (the tester: «паті вікно та вікно налаштування паті - не перетягуються»): a card placed by its own
// layout moved by a press on its empty part - its shift from that place (the target's pixels, kept while the game
// runs); it follows the game's cursor while the button is held. begin() at the press (the target's point), apply()
// each frame to the layout's x and y (w, h its size) - kept inside the screen, a hand of it at least (core/card_shift)
struct CardDrag : cardshift::Shift {
    bool dragging = false;

    void begin(float tx, float ty) {
        dragging = true;
        grab(tx, ty);
    }
    void end() { dragging = false; }
    void apply(int& x, int& y, int w, int h, int targetW, int targetH, double k, float hand) {
        int cx = 0, cy = 0;
        if (dragging) {
            if (!readGameCursor(cx, cy) || !buttonHeld()) {
                dragging = false;
            } else {
                follow(float(cx) * float(k), float(cy) * float(k));
            }
        }
        Shift::apply(x, y, w, targetW, targetH, hand);
        (void)h;
    }
};

}  // namespace uagfx::win
