#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "core/gnd.hpp"
#include "core/near_ring.hpp"

namespace uagfx::landlight {

// 3.0.27-beta.62 (F150; TestHD 24.12, um_fild03 looking north east: past its edge a square in another light;
// gef_fild02's north a third darker than its meadow): the land past the edges lay in one light and one colour for the
// whole map - the mean of all its ground with the shadows painted on it: by over 16 of 255 off the ground beside it
// on 520 of the 662 sides of the sheet's 180 maps. Now each place of it lies in those of the ground nearest to it -
// ours', a neighbour's of the near ring -, the farther off the more of it told together, by all of it at the end.
// The ground is told by blocks of it, each by its lit cells: of its light and its colour the mean of those lighter
// than its middle one, the lightest fifth left out - no shadow of a tree, no patch of snow or sand.
constexpr int kBlock = 8;                     // cells a block's side
constexpr int kWhole = 16;                    // of its 64 telling cells, those it counts whole by
constexpr float kFrom = 0.5f, kTo = 0.8f;     // of them by their light, the darkest first: those it is told by
constexpr float kRound[3] = {1.0f, 1.5f, 2.5f};  // a place's squares of ground: half a side by how far off it is

struct Look {
    float light = 1.0f;                  // of the painted light, 0-1
    float tint[3] = {1.0f, 1.0f, 1.0f};  // of the ground's own colour
    float ours = 1.0f;  // how much of the ground it is told by is ours - the neighbours' keeps its painted shadows
};                      // where the real ones are drawn (sun_shadows::Sunless)

class Field {
public:
    bool any() const { return !looks_.empty(); }
    Look at(float x, float y) const;  // a point of our grid (a corner's numbers: a cell's first corner its own)

private:
    friend class Maker;
    int first_[2] = {0, 0}, width_ = 0, height_ = 0;  // the first block's first cell; blocks
    std::vector<std::array<float, 5>> looks_;         // a block's, by its middle: the light, the colour's three, ours
};

// Told for `reach` cells past the ground. What tells: dry ground in an ordinary picture - none the land takes (taken:
// outskirts::fillerCellsOf's, 1 a cell), none under the water (level: the map's, up along -y, NaN none), none in the
// makers' dark paint (outskirts::kDarkMost) but on a map mostly in it. None of it told: any() false
Field fieldOf(const gnd::Ground& g, const std::vector<uint8_t>& taken, float level, int reach);
// The same by the near ring's merged ground, before its light is eased; surface: its corners' waters
// (ringwater::Waters::surface), taken and level: ours'. None by a cell lit by another's lightmap, none by a pit's
Field fieldOf(const nearring::Merged& m, const std::vector<float>& surface, const std::vector<uint8_t>& taken,
              float level, int reach);

}  // namespace uagfx::landlight
