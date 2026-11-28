#pragma once
// 3.0.24-beta.59 (the owner on beta.58: «идея правильная но смотрится квадратно»): the real horizon's textures - each
// picture of the far land kept small, kTexSide square with its levels down to one texel, the colour as shown (its
// square the linear light the strip holds), the see-through (the game's magenta key, a TGA's alpha) in alpha; the
// levels averaged in linear light over the texels kept (no magenta bleeding in). The raster samples them by the
// triangles' UVs, a level by how many of the picture's texels fall in a strip texel. No Windows here.
#include <cstdint>
#include <vector>

namespace uagfx::realhz {

constexpr int kTexSide = 32;

struct FarTexture {
    std::vector<std::vector<uint8_t>> levels;  // kTexSide, /2 .. 1: RGBA8, the colour as shown, alpha 0..255
    float mean[3] = {0, 0, 0};                 // linear, over the texels kept
    bool cut = false;                          // some texel see-through
};

// From a decoded picture (pack::decodeBmp/decodeTga's ARGB; `alpha`: a TGA's own, else the magenta key); false: none
bool farTextureOf(const std::vector<uint32_t>& argb, int w, int h, bool alpha, FarTexture& out);
// At uv (wrapped) on `level` (clamped), the nearest texel: linear rgb and alpha 0..1
void sample(const FarTexture& t, int level, float u, float v, float rgba[4]);

}  // namespace uagfx::realhz
