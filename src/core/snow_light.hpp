#pragma once

namespace uagfx::snowlight {

// 3.0.28-beta.1 (the look at the top view over the MCP 27.12): the winter's snow is lit by the picture round a point.
// It was read in twenty-six far-apart pixels for each one of the picture: the dearest part of the living ground's pass
// (0.32 of its 0.46 ms on an RTX 5060 Ti), and a roof's rows of tiles came through as a woven cloth. Now two small
// pictures are made of it first (snow_light_down_ps, snow_light_wide_ps, snow_light_ps) and ground_life_ps reads one
// texel: the light at the point, spread evenly over some five pixels, and the light a fifth of the picture round it.
struct Size {
    int width = 1, height = 1;
    bool operator==(const Size& o) const { return width == o.width && height == o.height; }
};
Size quarterOf(int width, int height);     // the light at a place: a texel to four by four pixels
Size wideOf(int width, int height);        // the light round it: a texel to eight by eight of those

// What of the snow holds on a leaf hanging down (0-1), up the share its face looks up (0 upright, 1 level), green how
// green its picture is, high how surely it is over the ground: a palm's leaf tips stood bright green and hard-edged
// among the white ones - each facet by its own slope. A banner or a wall, upright, takes none.
float frostOf(float up, float green, float high);

// How much of a roof's snow lies on a face looking up by `up`; `round` the same of the surface some way round the
// point, `ragged` (-0.5 to 0.5) the edge's wander: over a ridge the snow ends in a ragged edge, not in a ruler's line
float roofHoldOf(float up, float round, float ragged);

// 3.0.28-beta.29: how much of a turfed bank's snow lies (0-1): a low mound or a house's grassy base stood bare green in
// the white. red, green, blue its picture's colour, up as above, over how far it is above the ground drawn under it
// (the world's units; 3.0.28-beta.30: not above the cells walked on, they are the turf's own top). Wood, thatch and
// stone keep their own rule, as does the ground itself and what stands higher.
float turfOf(float red, float green, float blue, float up, float over);

}  // namespace uagfx::snowlight
