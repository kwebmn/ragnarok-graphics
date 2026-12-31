#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/frame.hpp"

// 3.0.29-beta.36 (the owner 31.12: «да, делай, начинай с Пронтеры и Лайтхальцена»): the windows of the towns' houses as
// marked by hand on the game's textures - which texels are glass, which windows burn at night and in which of two warm
// tones. A texture is known by the AI pack's key (the game's own texels), so no file of the game's is needed; the
// towns' textures without a window are known too: what material_ps takes for a pane there (a brick's hole) stays dark.
// The table is made by the marks (uagfx-tools/town_windows: marks.txt, bars.txt, export.py).
namespace uagfx::townwin {

constexpr int kUnknown = -1;  // not a marked town's: the panes material_ps finds by itself

int find(uint64_t hash, int width, int height);  // the table's index, or kUnknown
// of a whole upload's pixels: their key worked out here, for a size the table has only
int ofUpload(const UploadCmd& u, const uint32_t* pixels, int width, int height);
bool sized(int width, int height);
int count();
int burning(int index);  // how many of its panes burn; 0: known, dark

// Its picture, every level of it (B8G8R8A8): red the burning glass, green its light on the wall beside it, blue the
// tone, alpha how bright the brightest of the window's own picture is (128 elsewhere)
struct Picture {
    int width = 0, height = 0;
    std::vector<std::vector<uint32_t>> levels;
};
bool picture(int index, Picture& out);  // false: none burns

// How far the night has them lit, 0..1 (night: 0..100, strength: its most;
// snow: how much of it lies, winter's windows light at dusk)
float lit(int night, int strength, bool winter, float snow);

}  // namespace uagfx::townwin
