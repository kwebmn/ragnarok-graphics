#pragma once
#include <cstddef>
#include <vector>

#include "core/breath.hpp"
#include "core/game_camera.hpp"
#include "core/garlands.hpp"
#include "core/map_axes.hpp"

namespace uagfx::holiday_sprites {

// 3.0.25-beta.6 (the owner 9.12 «делай все, все нравится» - the seasons page's 21 and 23): the holiday's lights as
// both renderers draw them (holiday_vs, holiday_ps: a quad each, added over the world) - the garlands' bulbs
// (core/garlands, the file's places) and the fireworks' sparks (core/holiday) turned to the screen, three float4s
// each: 0 x, y (the target's pixels), size (pixels), depth (the view's z; 0 none - over everything); 1 kind (0 a bulb,
// 1 a spark, 2 a flash), its streak behind it (pixels, x and y), how bright; 2 its colour.
// 3.0.25-beta.13 (the owner 9.12 «Зимние мелочи: сосульки по карнизам ... пар изо рта на морозе»): the winter's in
// the same list (Winter) - kind 3 an icicle (core/garlands Icicle): 0 its root, its width there (pixels), depth; 1 its
// tip from its root (pixels), how much of it shows (faded far off in the 3D view); 2 its colour by the day, where a
// glint running down it is now (0 its root - 1 its tip; below 0 none). Kind 4 a puff of breath
// (core/breath): 0 its middle, radius (pixels), depth (drawn before its character, as the game draws the sprite);
// 1 its own number (0-1), how thick; 2 its colour by the day. Icicles and puffs are laid over the world (their alpha
// takes what is under them), the lights added. The puffs first, the bulbs, the icicles the nearest first, the sparks
constexpr size_t kMost = 2560;  // 3.0.25-beta.13: 1024 before the icicles (Direct3D 11's level 10: 8192 texels wide)
constexpr float kBulbSize = 0.7f;  // world units
constexpr float kStreak = 0.06f;   // a spark's streak: where it was so long ago
constexpr float kGlintEvery = 30.0f, kGlintShare = 0.02f;  // an icicle's glint: every 30 seconds, 0.6 of a second
struct View {
    const float* viewToWorld = nullptr;  // 12 floats: the view's axes in the world (rows), then its place
    camera::Projection proj;
    float scale = 1.0f;                     // the target's pixels a game pixel
    float jitterX = 0.0f, jitterY = 0.0f;  // the upscaler's
    int width = 0, height = 0;              // the target's
    bool wide = false;                      // the 3D view: the fireworks in the world round the character
    map::Axes axes;                         // the file's places into the world; not known: no bulbs
    bool centreKnown = false;               // the character (the world's)
    float centre[3] = {0.0f, 0.0f, 0.0f};
};
struct Frame {
    float data[kMost * 3][4];
    size_t count = 0;
    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;  // the pixels the quads cover
    unsigned bulbs = 0, sparks = 0, icicles = 0, puffs = 0;
};
struct Winter {
    const std::vector<garlands::Icicle>* icicles = nullptr;  // the file's places
    const std::vector<breath::Puff>* puffs = nullptr;        // the world's
};
// night 0-1 (the bulbs and the sparks brighter at night), now the effects' clock (the bulbs' twinkle, the bursts),
// fireworks the show's strength now (core/holiday fireworksAt; 0 none). The 3D view's bursts before the camera: their
// way round the character turned into its sight
void build(const View& view, const std::vector<garlands::Bulb>& bulbs, const Winter& winter, float night, double now,
           float fireworks, Frame& out);
inline void build(const View& view, const std::vector<garlands::Bulb>& bulbs, float night, double now, float fireworks,
                  Frame& out) {
    build(view, bulbs, Winter{}, night, now, fireworks, out);
}

}  // namespace uagfx::holiday_sprites
