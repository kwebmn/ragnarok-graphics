#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace uagfx::spr {

// 3.0.24-beta.116 (the 3D combat concept https://uaro.kiev.ua/docs/combat-3d/, the looks: the crosshair and the
// lock's marks cut from the game's own data/sprite/cursors.spr - frames 6 the gem, 18 the dot, 23 the ring): the
// palette images of a game sprite file. «SP», its version (minor, major), the palette images' count, from 2.0 the
// true-colour ones' count (left out here); each palette image its width, height and indices - from 2.1 its zeros as
// runs (0, count); the palette's 256 colours (r, g, b, unused) the file's last 1024 bytes. Index 0 is clear.
struct Image {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;  // straight alpha: 255 or 0
};
// The palette images in their order; empty with `error` said: not a sprite, cut short, or no palette (1.0)
std::vector<Image> decode(const std::vector<uint8_t>& file, std::string& error);

}  // namespace uagfx::spr
