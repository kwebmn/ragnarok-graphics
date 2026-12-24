// 3.0.27-beta.58 (F119; ayothaya's south east on TestHD 23.12: a black wall 110 high between the next map's river and
// the sea past it; louyang's: the sea 107 over lou_fild01's own): the sea past the edges lay at one level, our map's
// water's - a fountain's or a mountain lake's on 131 of the 180 rings, whose map is no sea's -, and ended over the
// lower waters and lands round it as an upright side. The census of the 180 rings, the cells' sides it stood over by
// more than 20 units: 10496 along the near ring's edge (71 maps), 42386 along the next maps' (150); a neighbour's sea
// over ours: 5182
// So: one surface over the corners of our grid, held at the waters of the seas it meets, each at its own level, and
// between them as a film stretched over them (every corner the mean of the four round it)
#pragma once
#include <cstdint>
#include <vector>

namespace uagfx::seasurface {

// a corner of our grid where a map's own water ends by the sea past the edges, that water's level there (lifted, up
// is -y); `sea`: a sea's map (nearring::seaMap) - the surface is held there; another's (a river's mouth, a lake by
// the edge) where it lies within kMeets of the surface the seas give, the whole of a shore met so in one place - a
// lake further over it is the land's -, and wherever it lies lower: no river runs up into a sea (3.0.27-beta.59:
// ayo_fild01's south end, the town's sea 133 over its river behind a straight bank of grass across the mouth).
// `shore`: dry ground a little lower than it, the sea laid down to it - after all of the waters
struct End {
    int x = 0, y = 0;
    float level = 0.0f;
    bool sea = false;
    bool shore = false;
};
constexpr float kMeets = 24.0f;
// the film is worked out for every kStep-th corner, the ones between on the lines between those: no eye tells it from
// one of every corner, a sixteenth of its time. The corners it is held at have their very levels
constexpr int kStep = 4;

class Surface {
public:
    Surface() = default;
    Surface(int x0, int y0, int across, int down, float level)
        : x0_(x0), y0_(y0), across_(across), down_(down), level_(level) {}
    float at(int x, int y) const;  // off its box: the nearest corner's
    bool flat() const { return film_.empty(); }
    size_t held = 0, mouths = 0, shores = 0;  // the corners it is held at: the seas', the others', the shores'

private:
    friend Surface over(int, int, int, const std::vector<End>&, float);
    int x0_ = 0, y0_ = 0, across_ = 0, down_ = 0;
    float level_ = 0.0f;       // of a flat one
    int wide_ = 0;             // corners of the film's rows
    std::vector<float> film_;  // empty: flat
    std::vector<float> held_;  // of every corner: its level, NaN not held
};

// Over the corners of a map of `width` x `height` cells and `ring` cells round it; `level`: where nothing holds it
Surface over(int width, int height, int ring, const std::vector<End>& ends, float level);

}  // namespace uagfx::seasurface
