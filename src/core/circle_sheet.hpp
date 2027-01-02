#pragma once
#include <array>
#include <cstdint>

#include "core/config_choices.hpp"
#include "core/window_panel.hpp"

namespace uagfx::herocircle {

// 3.0.29-beta.90 (the owner 2.01.2027: «надо както визуально кружечек с персонажем влевом верхнем углу всетаки
// улучшить»; of the page's three looks: «В. «Шар»», the character inside it, its hat over the ring): what of the
// character's circle stands still, painted once for its size - its rims, channels, glass, plate, the lit tubes as
// whole rings. The rest is triangles over it (core/circle_draw). Lengths are in the circle's units: it is 62 across,
// its middle at 0, 0
constexpr float kAcross = 62, kHalf = kAcross / 2;

// Where the character stands in it: the hole it looks out of, a game pixel of it in units, how far its head is under
// the middle
struct Hole {
    float r = 26, size = 1.16f, down = 3.4f;
};
Hole holeOf(CircleLook look);
constexpr float kOrbArt = 19.5f;  // the class' portrait in the ball: a smaller round, the liquid seen about it

// The tubes: from `in` to `out`, clockwise from `from` by `turn` (radians; the SP of two arcs runs back from its end)
struct Tube {
    float in = 0, out = 0, from = 0, turn = 0;
    bool back = false;
};
Tube hpTube(CircleLook look);  // the ball has none: its HP is the liquid
Tube spTube(CircleLook look);

// Its pictures: what lies under all (a low HP's its own), what lies over the liquid, the whole lit rings, the level's
// plate, the red glow round it, the hole's round in white, rays in it, the portrait's rim, a soft spark, a dot, white
enum class Part : uint8_t {
    Ground, GroundLow, Front, Hp, HpLow, Sp, Plate, Alarm, Round, Rays, ArtRim, Spark, Dot, White, Count
};
struct Place {
    int x = 0, y = 0, side = 0;  // a square of the sheet, the circle's middle (or the part's own) in its middle
    float reach = 0;             // from the middle to its edge, in units
};
struct Sheet {
    CircleLook look = CircleLook::Plain;
    float unit = 0;  // the target's pixels to a unit it was painted for
    panel::Picture picture;
    std::array<Place, size_t(Part::Count)> at{};
    const Place& of(Part p) const { return at[size_t(p)]; }
};
Sheet paint(CircleLook look, float unit);

// The level's plate: its middle under the circle's, its width and height
struct Plate {
    float down = 24.8f, w = 24, h = 12.4f;
};
Plate plateOf(CircleLook look);

}  // namespace uagfx::herocircle
