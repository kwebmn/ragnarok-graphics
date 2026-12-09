#pragma once
#include <cstddef>
#include <vector>

#include "core/game_camera.hpp"
#include "core/garlands.hpp"
#include "core/map_axes.hpp"

namespace uagfx::holiday_sprites {

// 3.0.25-beta.6 (the owner 9.12 «делай все, все нравится» - the seasons page's 21 and 23): the holiday's lights as
// both renderers draw them (holiday_vs, holiday_ps: a quad each, added over the world) - the garlands' bulbs
// (core/garlands, the file's places) and the fireworks' sparks (core/holiday) turned to the screen, three float4s
// each: 0 x, y (the target's pixels), size (pixels), depth (the view's z; 0 none - over everything); 1 kind (0 a bulb,
// 1 a spark, 2 a flash), its streak behind it (pixels, x and y), how bright; 2 its colour
constexpr size_t kMost = 1024;
constexpr float kBulbSize = 0.7f;  // world units
constexpr float kStreak = 0.06f;   // a spark's streak: where it was so long ago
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
    unsigned bulbs = 0, sparks = 0;
};
// night 0-1 (the bulbs and the sparks brighter at night), now the effects' clock (the bulbs' twinkle, the bursts),
// fireworks the show's strength now (core/holiday fireworksAt; 0 none). The 3D view's bursts before the camera: their
// way round the character turned into its sight
void build(const View& view, const std::vector<garlands::Bulb>& bulbs, float night, double now, float fireworks,
           Frame& out);

}  // namespace uagfx::holiday_sprites
