#pragma once
#include "core/light_mode.hpp"

namespace uagfx::smallworld {

// 3.0.27-beta.72 (F175; R-KRM9B4, R-K52RGH: an Intel UHD 605 at 1920x1080 draws 21-25 frames a second in the
// super-light mode - its «the world at half the picture's size» was Direct3D 11's alone, and `api = auto` gives such
// laptops Direct3D 12): the map's ground and houses drawn smaller and laid into the whole picture, with their depth,
// before the first character. The characters, the monsters, the effects and the interface go over them at the
// picture's own pixels (small_lift_ps, win/gpu/small_world.cpp).

// 3.0.28-beta.1 (the look at the top view 27.12; an Intel UHD 605 at 1920x1080 held 30 frames a second with every
// effect off already, its card 31 ms a frame): keep_fps's last step, when there is no effect left to turn off - the
// world drawn at 75 %, then at 50 % for the rest of the game ([frames] keep_world). Holds while the slider stays where
// it was lowered from; a step that made the card's frame on the same map no shorter is taken back, for good this game
struct Cap {
    int from = 0;           // [quality] world_scale it was lowered from; 0: no cap
    int to = 0;             // the per cents drawn under it
    double beforeMs = -1;   // the card's frame before the step, below 0: not known (or another map since)
    bool refused = false;   // no use on this card
};
enum class Step { None, Lower, Back };
int drawnScale(int worldScale, const Cap& cap);  // the per cents: the slider's, or the cap's
// The card still slow with no effect left. `drawn` the per cents drawn now, all the modes counted; `can`: nothing else
// sizes the world (wanted); `gpuMs` below 0: not measured
Step lower(int worldScale, int drawn, bool can, double gpuMs, Cap& cap);

// The share of the picture's size the world is drawn at: the slider's (or the cap's) and the light modes', the least.
// 3.0.28-beta.1: with Direct3D 12 as well - it was the super-light mode's alone there
double shareOf(int worldScale, const light::Overrides& o);

// 3.0.28-beta.33 (a server's virtual machine 29.12): with no graphics card (Windows' software adapter) whole - making
// the smaller world larger cost the processor more than drawing it smaller spared (Direct3D 12 10.3 ms for 8.1; with
// Direct3D 11 27 frames a second for 28.7). A real card (an RTX 5060 Ti): 0.10 ms for 0.27
double shareOn(double share, bool software);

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
