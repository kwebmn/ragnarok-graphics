#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/glint.hpp"

namespace uagfx::uaui {

// 3.0.18-beta.7 (the RmlUi spike, Claude Doc «Концепция: единая библиотека интерфейса uaRO Graphics»): RmlUi's
// geometry as the game's own pretransformed vertices. A point in the target's pixels, its colour premultiplied ARGB.
struct Point {
    float x = 0, y = 0;
    uint32_t argb = 0;
    float u = 0, v = 0;
};
// 3.0.29-beta.76: triangles a part gives as they are (uikit/triangles shows them) - a map's square (core/minimap_draw),
// a kill's experience (core/exp_back, core/exp_sheet)
struct Triangles {
    std::vector<Point> points;
    std::vector<int> indices;
    void clear() { points.clear(), indices.clear(); }
};
// The scissor in the target's pixels: [x0, x1) x [y0, y1)
struct ClipBox {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    // 3.0.18-beta.61: a mask's convex outline (x, y pairs; empty none) - a rounded clip cut after the box
    std::vector<float> hull{};
};
// 3.0.18-beta.61: a mask's points moved by (dx, dy) and through `m` - their convex outline (x, y pairs)
std::vector<float> hull(const std::vector<Point>& points, float dx, float dy, const float* m);
// 3.0.18-beta.61: a linear gradient from (x0, y0) to (x1, y1) in the geometry's own pixels; stops at 0..1, colours
// premultiplied ARGB
struct Gradient {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 1;
    struct Stop {
        float t;
        uint32_t argb;
    };
    std::vector<Stop> stops;
    bool repeating = false;
    // 3.0.18-beta.63: radial - (x0, y0) its middle, (x1, y1) its radii; stops along the distance over them
    bool radial = false;
};
// The geometry cut along the stops between its ends and each vertex coloured by its place (its own colour times it)
void shade(std::vector<Point>& points, std::vector<int>& indices, const Gradient& g);
// 3.0.18-beta.61: a soft ring round the box (x, y, w, h, corner radius r): `argb` at its edge to nothing `blur` out
void softRing(float x, float y, float w, float h, float r, float blur, uint32_t argb, std::vector<Point>& points,
              std::vector<int>& indices);
// 3.0.25-beta.7 (the seasons page's 26: «зимняя тема окон»): frost on a box w x h (its corners' radius r, `dp` the
// pixels of a dp) - snow lying along its top (its lower edge in lumps, above the title's line) and feathery needles
// in from its corners along its edges, the top's longer (the cold settles there); soft lines (their sides fading to
// nothing), `argb` (premultiplied) at their roots fading along; its middle clear for the words; `seed` the box's own -
// the same pattern each time it is meshed
void frost(float w, float h, float r, float dp, uint32_t argb, uint32_t seed, std::vector<Point>& points,
           std::vector<int>& indices);

// One draw of RmlUi's: its triangles (`indices`, three a triangle) moved by (dx, dy), through `m` (RmlUi's 4x4
// column-major transform; null none), clipped to `clip` (null none; a cut triangle a fan, its colour and uv
// interpolated), then into the game's pixels - (x - half) / k, as the driver's pictures (win/picture_draw) - and
// appended to `out` as a triangle list (z 0, rhw 1)
void triangles(const std::vector<Point>& points, const std::vector<int>& indices, float dx, float dy, const float* m,
               const ClipBox* clip, float k, float half, std::vector<glint::Vertex>& out);

// 3.0.21-beta.8 (R-SPPSF3: «Налаштування» open on a long entry - 93 geometries meshed anew every frame): a geometry
// meshed for a place, a cut and a transform is meshed again only when one of them changes - one cut away whole too
// (its mesh empty: an empty mesh was taken for «not meshed yet», and every row scrolled out of a pane was cut again
// each frame)
struct Meshed {
    bool made = false;
    float dx = 0, dy = 0, k = 0, half = 0;
    bool clipped = false, transformed = false;
    ClipBox clip{};
    float m[16] = {};
    std::vector<glint::Vertex> v;  // as triangles() gives them
};
// The geometry's triangles at this place in `c.v` - kept when `c` holds them for it, else meshed (true: meshed anew)
bool meshAt(Meshed& c, const std::vector<Point>& points, const std::vector<int>& indices, float dx, float dy,
            const float* m, const ClipBox* clip, float k, float half);

// UTF-8 (RmlUi's strings) as code points; a byte that starts no character is U+FFFD
std::u32string codepoints(std::string_view text);

}  // namespace uagfx::uaui
