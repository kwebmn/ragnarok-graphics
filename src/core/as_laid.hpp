// 3.0.27-beta.64 (F157, hu_fild03 GAT 379,280 looking east: the hillside to Hugel in pale rectangles, brown and green
// meeting in one straight line; the desert round Morocc in stripes, cmd_fild01's and hugel's west in a grid of rock):
// where the ring draws ground no makers laid - its lids over their black borders, the gaps between two maps, a map's
// last cells on over the next one's - a map's edge was repeated row by row, or mirrored. It goes on as its makers lay
// it: they lay tiles, a part of a picture a cell, and what they put beside one elsewhere in the map comes beside it
// here: the likeliest by what lies on each side of it, by how the ground falls there and by what there is near by -
// first the picture, one it goes on with before a new one, then its part, in their order. A tile they laid once, beside
// the desert's one skeleton, would call for another there each time: of a rare one what lies beside it where they laid
// it turned or mirrored says a word too, and where that is little, what lies beside its picture. Level ground learns
// from their level ground alone (a cliff's foot is no lawn's), a slope from all of it. A layer at a time out from the
// edge, then each cell by all four beside it until none changes.
// Their own hand is the measure: under the black paint of 424 of the 731 maps' borders 160133 cells wear a picture
// still. Of the 67180 of them that lie as it was laid for, on the ring's 180 maps, this gives the very picture to
// 97.9 % and its very part to 85.9 % - the edge's row over again 92.2 and 5.5, a mirror 92.9 and 5.0.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include "core/gnd.hpp"
#include "core/parallel.hpp"

namespace uagfx::aslaid {

struct Ask {  // a cell to lay: where, in the ground's cells, off its grid too; its corners' heights
    int x = 0, y = 0;
    float h[4] = {};
};

// one map's makers' work, and more of it
class Work {
public:
    // g's cells in the box from (x0, y0) up to, not with, (x1, y1); theirs: whether one of them (its .gnd's number) is
    // their work
    Work(const gnd::Ground& g, int x0, int y0, int x1, int y1, const std::function<bool(size_t cell)>& theirs);
    // a surface of g's for each cell asked, in their order - its picture and its part of it, no light of that cell;
    // -1: neither theirs nor another asked is beside it
    std::vector<int32_t> over(const std::vector<Ask>& asks) const;

private:
    class Laying;
    struct Next {  // a tile beside another in so many places
        int32_t tile = 0;
        float times = 0.0f;
    };
    // 3.0.29-beta.46: all of them one after another in next_, not each in memory of its own - six maps laid at a time
    // stood in line for it longer than they worked
    struct Beside {
        uint32_t from = 0, count = 0;  // in next_
        float all = 0.0f;              // their times together
        bool told = false;
    };
    int32_t at(int x, int y) const;  // the tile at a cell of the ground's, -1 none of theirs
    // what lies that way beside a tile - on their level ground alone, or on any; beside it turned and mirrored as they
    // laid it, all of it turned back; and beside its picture, any part of it
    const Beside& beside(int32_t tile, int way, bool level) const;
    const Beside& turned(int32_t tile, int way) const;
    const Beside& besideIts(int32_t tile, int way) const;
    template <class Body>
    void each(const Beside& of, const Body& body) const {  // (what the body asks for may move them)
        for (uint32_t k = of.from; k < of.from + of.count; ++k) body(Next(next_[k]));
    }
    void add(Beside& to, int32_t tile, float times) const;  // one of them at a time
    const Beside& done(Beside& out) const;
    bool tells(int32_t tile, int way, bool level) const;  // whether it says what lies there
    // how much more of each picture there is near by a square of cells than all over the map, its root
    const float* round(int32_t square) const;
    uint32_t cellsOf(int32_t tile) const { return first_[size_t(tile) + 1] - first_[size_t(tile)]; }

    int x0_ = 0, y0_ = 0, wide_ = 0, high_ = 0;
    std::vector<int32_t> tiles_;           // a surface of the ground's each
    std::vector<int32_t> of_;              // the box's cells' tiles, row by row
    std::vector<uint8_t> level_;           // whether each of them is
    std::vector<uint32_t> first_, cells_;  // a tile's cells one after another
    std::vector<float> lies_, lying_;      // how many of a tile's cells lie so and so; of all of them
    std::vector<int32_t> pictures_;        // a tile's picture, numbered as they come
    std::vector<uint32_t> firstOf_, tilesOf_;  // a picture's tiles one after another
    int across_ = 0, down_ = 0;            // the box in squares of cells
    std::vector<uint32_t> here_, all_;     // each picture's cells: a square's after another's; in the box
    std::vector<int32_t> images_;          // each tile in the eight turns of a square, -1 none of theirs
    mutable std::vector<Beside> beside_, turned_, besideIts_;
    mutable std::vector<Next> next_;
    mutable std::vector<int32_t> adding_;  // add's tiles; how often each, none after done
    mutable std::vector<float> times_;
    mutable std::vector<float> round_;  // a square's pictures' after another's
    mutable std::vector<uint8_t> roundTold_;
};

constexpr int kReach = 10;  // cells: a map goes on over the next one's, and past the ring, no further
constexpr int kDeep = 24;   // over cells of no map's (a gap filled between two: 16 wide at most)

// each map of a ring on past its own ground, over the maps after it alone: where two meet the first goes on over the
// other (core/seam_rim)
class Past {
public:
    // whose: the map each of g's cells shows, -1 none; maps: how many; deep: the cells no map laid (empty: none).
    // Past g's grid and over its cells with no top the ground lies on as the edge does along itself, less and less
    // run (3.0.27-beta.70): the helpers, a map each
    Past(const gnd::Ground& g, const std::vector<int16_t>& whose, int maps, const std::vector<uint8_t>& deep,
         const parallel::For& run = nullptr);
    // what `map` has at a cell of g's, off its grid too: a surface of g's; -1: its own ground or that of a map before
    // it, or none within reach. off: how far from its nearest cell, 0 on its own, -1 out of reach
    int32_t at(int map, int x, int y, float* off = nullptr) const;
    int whose(int x, int y) const;  // -1 off the grid too
    int maps() const { return int(boxes_.size()); }

private:
    void lay(const gnd::Ground& g, int map, const std::vector<uint8_t>& deep);
    struct Box {  // a map's cells and those within kDeep of them
        int x0 = 0, y0 = 0, wide = 0, high = 0;
        std::vector<int32_t> surface;
        std::vector<float> off;
    };
    int width_ = 0, height_ = 0;
    std::vector<int16_t> whose_;
    std::vector<Box> boxes_;
};

}  // namespace uagfx::aslaid
