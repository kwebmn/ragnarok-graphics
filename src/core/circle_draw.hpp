#pragma once
#include "core/circle_life.hpp"
#include "core/circle_sheet.hpp"
#include "core/uaui_mesh.hpp"

namespace uagfx::herocircle {

// 3.0.29-beta.90: the character's circle as it stands this frame, in triangles of the card: what lies under the
// character and over it from the still pictures (core/circle_sheet), the character from its own (core/hero_bust)

// The character's pictures: squares as large as the circle, `across` of them in a row, a pixel between them
struct Figures {
    panel::Picture picture;
    float unit = 0;  // the target's pixels to a unit they were made for
    int side = 0, across = 1;
    Counts counts;
    bool art = false;  // its class' portrait: a round of the hole alone
};

struct Drawn {
    uaui::Triangles under, person, over;
    void clear() { under.clear(), person.clear(), over.clear(); }
};
// Its middle at (x, y), `unit` pixels to a unit - not always what its pictures were painted for (a new size's are not
// ready yet); of their pictures the sizes alone are read (their pixels are the card's by then)
void draw(const Sheet& sheet, const Figures& figures, const Shown& now, float x, float y, float unit, Drawn& to);

// The liquid's surface `across` units from the middle: how far it stands over its still level, in units
float wave(float across, double ms, float phase);

}  // namespace uagfx::herocircle
