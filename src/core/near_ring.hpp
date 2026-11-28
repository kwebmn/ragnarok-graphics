#pragma once
// 3.0.24-beta.61 (docs/superpowers/specs/2026-11-29-near-ring-design.md; the owner 29.11: «Вариант 1: соседи в 3D
// вплотную», «всем»): the 3D view's near ring - this map's ground and its neighbours' on the world sheet merged into
// one ground: their cells where the sheet puts them (to the ground's cells), lifted to this map's level, their
// textures (by name, once) and lightmaps (an alike one once) after this map's own, whose indices stay as they are;
// ours kept wherever a neighbour meets it, the first neighbour's where two meet; the seam eased into ours. The third
// mesh of the own ground is built of the ring alone (ringOnly), moved to this map's middle. No Windows here.
#include <cstdint>
#include <vector>

#include "core/gnd.hpp"
#include "core/terrain.hpp"

namespace uagfx::nearring {

constexpr int kStitch = 8;  // cells past this map's edge its heights ease over

struct Piece {
    const gnd::Ground* g = nullptr;
    float dx = 0, dz = 0;  // its middle from ours, the game's cells (two a ground cell): +x east, +z north
    float lift = 0;        // world units added to its heights (up is -y)
};

struct Merged {
    gnd::Ground g;
    int ox = 0, oy = 0;          // this map's first cell in it
    std::vector<uint8_t> near;   // a cell's: 1 a neighbour's
};

Merged merge(const gnd::Ground& ours, const std::vector<Piece>& pieces);
// The neighbours' corners within `cells` of this map's place eased (smoothstep) from its edge's heights to their own
void stitch(Merged& m, int cells);
// The merged ground with this map's own cells taken away (no top, no walls): the ring alone
gnd::Ground ringOnly(const Merged& m);
// A mesh built of the merged ground (terrain::build: its middle at 0) moved so that this map's middle is at 0
void moveToOurs(terrain::Mesh& mesh, const Merged& m, const gnd::Ground& ours);

}  // namespace uagfx::nearring
