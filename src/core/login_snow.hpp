#pragma once
#include <cstdint>
#include <vector>

namespace uagfx::loginsnow {

// 3.0.25-beta.7 (the seasons page's 27: «зимний экран входа»): snow falling over the login screen (win/login_card)
// and over the launcher's winter picture (app/launcher_view) - each flake by the time alone (no state: the same
// picture for the same moment), three depths (the far ones small, slow and faint), drifting with the wind and swaying;
// 3.0.25-beta.8 about one a 4200 square pixels of the interface's own size (beta 7's one a 9000, smaller, looked like
// stars on the dark and was not seen on the light snow). `scale` the interface's size (the flakes and their speeds with
// it; a quarter as many at twice the size: the same look).
struct Flake {
    float x = 0, y = 0;  // its middle in the picture's pixels
    float size = 0;      // across
    float alpha = 0;     // 0-1
    int depth = 0;       // 0 far, 1, 2 near
};
void flakes(double seconds, int width, int height, float scale, std::vector<Flake>& out);

// 3.0.25-beta.8: how a flake is drawn - three discs round its middle, the rim first: a grey-blue rim (it shows the
// flake over the light snow, a soft glow over the dark), a soft middle, the white core. `radius` in the flake's sizes,
// `alpha` in its own
struct Layer {
    float radius;
    uint32_t rgb;
    float alpha;
};
inline constexpr Layer kLayers[3] = {{1.15f, 0x7C8AA0u, 0.3f}, {0.75f, 0xF2F6FFu, 0.5f}, {0.45f, 0xFFFFFFu, 1.0f}};

// The login screen's quads for the flakes (it has no circles): each layer 4 pixels across or more a plus of three
// quads, none over another (its alpha even), a smaller one a square of the disc's area; ARGB not premultiplied
struct Dot {
    float x, y, w, h;
    uint32_t argb;
};
void dots(const std::vector<Flake>& flakes, std::vector<Dot>& out);

}  // namespace uagfx::loginsnow
