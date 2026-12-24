#pragma once
#include <cstdint>
#include <vector>

#include "core/near_ring.hpp"

namespace uagfx::landpictures {

// 3.0.27-beta.62 (F152; ve_fild03 from above: its own grey rock all round Veins' brown fields, Hugel's lawn against
// the snow of the field past its north, gef_fild02's meadow against Sograt's sand - along the neighbours' outer edges
// in straight lines, 1534 of the 2031 runs of 16 cells still over 24 of 255 apart there on the sheet's 180 rings):
// the land past the edges wore this map's own pictures alone, past the neighbours too. Where a neighbour of the near
// ring is the ground nearest to it the land goes on in that one's: the most common plain picture of the ring's cells
// by its outer edge round there - the wider round the farther off, as outskirts::Plan::picture takes ours -, its
// border with the next one's land in bends
constexpr int kDeep = 12;    // cells in from the ring's outer edge that count (outskirts' kPictureDeep)
constexpr int kLevels = 6;   // the windows: outskirts::kWindow cells each way, twice as wide at each level

class Field {
public:
    bool any() const { return !best_.empty(); }
    // the picture a cell of the land wears, its number in the merged ground (ours' first, as in ours'); (x, y) our
    // grid's, past our map; `under`: the bed's under the water, else the dry land's. -1: the ground nearest is ours,
    // or none such round there - ours' own way then
    int at(int x, int y, bool under) const;
    float spanOf(int picture) const;  // how much of it a cell shows
    float offOf(int x, int y) const;  // how far off the nearest of the maps lies, ours or a neighbour (cells)

private:
    friend class Maker;
    struct Rect {
        int x0, y0, x1, y1;  // the merged grid's cells, x1 and y1 past it
    };
    int nearest(int x, int y, int& ex, int& ey, float& off) const;  // 0 ours, 1 a neighbour's: its cell, how far off
    int ox_ = 0, oy_ = 0, wide_ = 0, high_ = 0;  // our first cell; blocks of the merged grid
    uint32_t seed_ = 0;
    std::vector<Rect> rects_;    // ours first
    std::vector<int16_t> best_;  // dry then the beds', by the level, the block
    std::vector<float> spans_;
};

// m: the ring as it is drawn; surface: its corners' waters (ringwater::Waters::surface), level: our map's (up along
// -y, NaN none); plain: by the merged ground's pictures, whether the land may be covered in one
// (outskirts::plainPicture)
Field fieldOf(const nearring::Merged& m, const std::vector<float>& surface, const std::vector<uint8_t>& plain,
              float level, uint32_t seed);

}  // namespace uagfx::landpictures
