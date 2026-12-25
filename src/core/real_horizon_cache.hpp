#pragma once
// 3.0.24-beta.58 (docs/superpowers/plans/2026-11-28-real-horizon.md, task 4): the real horizon's strip kept on disk
// (uaro-graphics\cache\horizon\<map>.hz) - a later visit reads it at once. Its key: the bake's version, the landmarks'
// raise K, the world sheet's hash, each neighbour's name and size, the strip's size; another key - baked anew.
#include <cstdint>
#include <string>
#include <vector>

#include "core/real_horizon_raster.hpp"

namespace uagfx::realhz {

constexpr int kBakeVersion = 15; // 3.0.24-beta.59: the pictures, the faces turned to the eye, the soft edges;
                                 // 3.0.24-beta.60: the models raised, not the ground; the open sea; the even last row;
                                 // 3.0.24-beta.70: the gaps by a sea's map the sea (Q3, R-WHF87X);
                                 // 3.0.24-beta.82: blackened surfaces left out, the near ring's fields whole
                                 // 3.0.24-beta.102: the game's magenta key (all but magenta too)
                                 // 3.0.27-beta.47: the far maps' edges down to the land, the eye over the sea
                                 // 3.0.27-beta.48: the world map painting's open sea; the land not in the makers'
                                 // dark paint
                                 // 3.0.27-beta.51: the sea in its map's water's colour, marked; the land not in the
                                 // sea bed's or a picture's under the makers' paint, all of it in this map's light
                                 // 3.0.27-beta.52: the waters' own pictures read (.jpg)
                                 // 3.0.27-beta.53: no sea by a map that is a sea's by its makers' black frame alone
                                 // 3.0.27-beta.54: the Mjolnir mountains not raised, a town's models each with what
                                 // carries it (footModels)
                                 // 3.0.27-beta.58: under the far land what there is where the 3D ends, by direction;
                                 // the sea's mark in the shadow's part
                                 // 3.0.27-beta.59: the rows under kRiseLow
                                 // 3.0.27-beta.63: comodo's black frame left out (outskirts::nameFiller)

std::string cacheKey(int version, float k, uint64_t sheetHash, const std::vector<std::string>& neighbourStamps, int w,
                     int h);
// A header (magic, the key) and both layers deflated
std::string encode(const std::string& key, const Strip& s);
// False: not a strip, cut short, or made under another key
bool decode(const std::string& bytes, const std::string& key, Strip& out);

}  // namespace uagfx::realhz
