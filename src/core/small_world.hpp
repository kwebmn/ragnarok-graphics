#pragma once
#include "core/light_mode.hpp"

namespace uagfx::smallworld {

// 3.0.27-beta.72 (F175; R-KRM9B4, R-K52RGH: an Intel UHD 605 at 1920x1080 draws 21-25 frames a second in the
// super-light mode - its «the world at half the picture's size» was Direct3D 11's alone, and `api = auto` gives such
// laptops Direct3D 12): the map's ground and houses drawn smaller and laid into the whole picture, with their depth,
// before the first character. The characters, the monsters, the effects and the interface go over them at the
// picture's own pixels (small_lift_ps, win/gpu/small_world.cpp).

// The share of the picture's size the world is drawn at: with Direct3D 11 by [quality] world_scale and the light modes,
// with Direct3D 12 by the super-light mode alone (the slider and the battery saver's 75 % are the other's, as their
// hints say)
double shareOf(int worldScale, const light::Overrides& o, bool direct3D11);

// Is it drawn smaller: not under DLSS or TAA (their world has a size of its own), nor with several samples a pixel, and
// for a whole pixel less at least
bool wanted(double share, bool upscaled, int samples, int width, int height);

// The small picture of a width x height one, no row or column lost at the ends
struct Size {
    int width = 0, height = 0;
};
Size sizeOf(int width, int height, double share);

// The whole picture's pixel p shows what stands at p x share among the small one's (Direct3D 7 counts from the pixels'
// middles: draw_vs): the texel there and the next, a b / c d, and how far past the first it lies - fx, fy. What it
// takes of the four, z their depths (1: nothing was drawn there):
// its depth - over one surface as the surface goes (a depth buffer is even across the picture, so a shadow on level
// ground is not striped), over an edge the nearest texel's: no pixel hangs between a roof and the street behind it;
// its colour, w - their bilinear weights, of texels with something drawn alone, so that no line of the empty picture's
// colour goes round a tree before the sky; where the nearest has nothing, that one's own.
struct Pixel {
    float z = 1.0f;
    float w[4] = {0.0f, 0.0f, 0.0f, 0.0f};
};
Pixel pixelOf(const float z[4], float fx, float fy);

}  // namespace uagfx::smallworld
