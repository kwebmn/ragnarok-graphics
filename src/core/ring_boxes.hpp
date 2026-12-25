#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/near_ring.hpp"
#include "core/ring_stands.hpp"
#include "core/rsm.hpp"
#include "core/rsw.hpp"

// 3.0.27-beta.68: what core/ring_stands and core/ring_spans tell the neighbours' models by (out of ring_stands.cpp) - a
// model as its map places it, the ground under it, what touches it
namespace uagfx::ringstands {

constexpr float kTouch = 1.0f;   // two whose boxes are so near touch
constexpr float kBroad = 0.25f;  // so much of the smaller one's plan shared: one over the other
constexpr float kInLine = 0.9f;  // the ways of two that go on from each other: the cosine
constexpr float kThin = 0.5f;    // no wider than that of its length: a wall, a fence, a rope bridge
constexpr float kEnd = 0.6f;     // so far from its middle to its end and further: what touches it there goes on from it

// named for going on from piece to piece up a slope: a wall, a fence, rails, stairs
bool goesOn(const std::string& file);

// what a model is: its file's name without its folder and number (no second byte of cp949 is a digit, '_', '-', '.')
std::string_view kindOf(std::string_view file);

// how far down a model goes: at its place, at the end of its length over that, at its side over that
using Fall = std::array<double, 3>;

inline double dot(const Fall& a, const Fall& b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

// the ground at a place of the neighbour's (its .rsw's x, z): its makers', and how far down the ring's lies from it;
// the same of its water, where that lies over it and the ring's still does
struct Under {
    float makers = 0.0f, change = 0.0f;
    float water = 0.0f, waterChange = 0.0f;
    bool wet = false;
    bool covered = false;  // the ring's water lies over its ground there, whatever its makers had
};

bool underAt(const nearring::Merged& m, const Place& p, float x, float z, Under& out, bool ours);

template <class Corners>
float within(const Corners& h, float u, float v) {  // a cell's height at a place in it
    return (h[0] * (1.0f - u) + h[1] * u) * (1.0f - v) + (h[2] * (1.0f - u) + h[3] * u) * v;
}

// the ring's ground there, whoever's, by the neighbour's own heights (its lift off); no ground: far below
float ringAt(const nearring::Merged& m, const Place& p, float x, float z);

// a model as the map places it (up is -y: lo[1] its top, hi[1] its bottom); its length on the plan, by the model's own
// axes; the ways it may lean: none, along that, across it too
struct Box {
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
    bool ours = false;                                  // its middle over our cells (Place::overOurs)
    float at[2] = {0.0f, 0.0f}, way[2] = {1.0f, 0.0f};  // its place; the way of its length, across it -way[1], way[0]
    float half[2] = {0.5f, 0.5f};                       // half its length, half its width
    float all[4] = {1e9f, 1e9f, -1e9f, -1e9f};          // all of it by that: from along, across to along, across
    float foot[4] = {1e9f, 1e9f, -1e9f, -1e9f};         // what of it lies within kFootUp of its bottom
    int leans = 0;
    bool leaves = false, afloat = false;  // a tree's; in the water

    Fall by(float x, float z) const {  // a place by its own measure: its ends 1 off its middle
        const float dx = x - at[0], dz = z - at[1];
        return {1.0, double((dx * way[0] + dz * way[1]) / half[0]), double((dz * way[0] - dx * way[1]) / half[1])};
    }
    Fall slope(float dx, float dz) const {  // how much it falls a unit that way
        return {0.0, double((dx * way[0] + dz * way[1]) / half[0]), double((dz * way[0] - dx * way[1]) / half[1])};
    }
    float middle(int side) const {  // of its length (0), of its width (1), by that measure
        return (all[side] + all[side + 2]) * 0.5f / half[side];
    }
    bool ends(int side, float x, float z) const {  // the place by an end of it (0), by a side of it (1)
        return std::fabs(by(x, z)[size_t(side) + 1] - double(middle(side))) >= double(kEnd);
    }
};

Box boxOf(const rsw::Model& at, const rsm::Model& file);

// two whose boxes touch, and where on the plan: from and to, the middle of that. New in .68: so do two, no plants, one
// of which lies over the other, no more than kOn up - rails 1.3 over their posts went without them (7 of the ring's 19
// decks over 8 off what stands under them, 12 in all now)
struct Touch {
    uint32_t of[2] = {0, 0};
    float from[2] = {0.0f, 0.0f}, to[2] = {0.0f, 0.0f};

    float middle(int axis) const { return (from[axis] + to[axis]) * 0.5f; }
};

// whether so much of their plans is shared that one lies over the other
bool under(const Box& a, const Box& b);

// told: those with a box
std::vector<Touch> touchingOf(const std::vector<Box>& boxes, const std::vector<uint8_t>& told);

}  // namespace uagfx::ringstands
