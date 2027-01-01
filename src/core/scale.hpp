#pragma once
#include "core/config_choices.hpp"
#include "core/image.hpp"

namespace uagfx {

// Stage 3 (docs/superpowers/specs/2026-10-13-stage3-resolution-design.md): the game keeps drawing at its own size L;
// the driver draws k times larger and shows the result in the window's real pixels.
struct ScalePlan {
    double s = 1.0;       // output / game, along the axis that limits the picture
    double r = 1.0;       // render scale (supersampling)
    double k = 1.0;       // game pixels -> target pixels
    int targetWidth = 0;  // the target and its depth buffer: the game's size times k, rounded
    int targetHeight = 0;
    Rect picture;         // where the whole frame goes in the output
};

constexpr int kMaxTarget = 16384;  // the largest Direct3D 12 texture side

// game: the client's resolution; output: the window's client area (real pixels when highResolution is on);
// renderScale: percent, 50-200 (0.58: under 100 drawn smaller than the picture). Never below the game's size: a
// smaller window shrinks a full-size frame. With
// highResolution off the frame is drawn at the game's size (k = 1), as in version 0.2. The target is size * k rounded
// in whole numbers, as fitPicture rounds: at 100 % it is exactly the picture, shown pixel for pixel.
ScalePlan planScale(int gameWidth, int gameHeight, int outputWidth, int outputHeight, int renderScale,
                    bool highResolution);

// 3.0.28-beta.15: the game's picture fills the window but for a strip of 2 pixels at most - Windows may stretch it
bool fillsWindow(int gameWidth, int gameHeight, int outputWidth, int outputHeight);

// 2.2.4: under a temporal upscaler (DLSS) the world's textures are sampled for the picture's pixels, not the world's
// fewer ones - their mip level lowered by log2(world / picture), as NVIDIA's DLSS guide has it: the upscaler gathers
// the finer texels over the jittered frames. worldScale and pictureScale: game pixels -> world, -> picture. Never
// above 0 (a world drawn larger keeps its levels); 0 for sizes unknown.
float upscaleMipBias(double worldScale, double pictureScale);

// Game pixels [x0, x1) in the target: [ceil(x0 k), ceil(x1 k)) - the pixels a quad with those edges covers once
// its vertices sit at x k + 0.5 (D3D12 pixel centres are on half-integers).
Rect scaleRect(const Rect& r, double k);

// The interface filter for a draw: 0 = none (plain sampling, as 0.2), 1 = sharp, 2 = smooth. Only interface draws, and
// only above k = 1 (review I2: at k = 1 the picture is exactly 0.2's).
int uiFilterMode(bool ui, double k, UiFilter filter);

}  // namespace uagfx
