#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_set>
#include <vector>

namespace uagfx::garlands {

// 3.0.25-beta.6 (the owner 9.12 «делай все, все нравится» - the seasons page's 21): the holiday's garlands along the
// towns' roofs ([effects] holiday_garlands) - their bulbs found in the game's own model draws taken back into the
// world (y down): a sloped face's lowest edge, level, that no other sloped face of the same draw shares (the roof goes
// no further down there: an eave, not a seam between its strips), kOverGround or more over the ground under it; a
// bulb every kSpacing units along it (at the world's multiples of it - the same bulbs whichever face and frame finds
// them), hanging kHang under it; each its colour (one of kColours) and its twinkle's phase, by its place. An edge
// shorter than kLeastEave none (a chimney's, a dormer's cap); a face its makers doubled (the back turned out) one;
// an edge not on the outline of the draw's roofs seen from above (within kOuter of the hull of the corners of its
// sloped faces kOverGround or more over the ground - not a ramp's, a step's) none - a raised part's, a dormer's
// inside it (Prontera's houses: up to seven rows a house without it)
constexpr float kSpacing = 5.0f, kHang = 0.8f, kOverGround = 8.0f, kLeastEave = 8.0f, kOuter = 2.0f;
constexpr int kColours = 5;
constexpr size_t kMostBulbs = 6000;  // Prontera's 2989, Payon's 2755 (3.0.25-beta.6, offline by their files)

struct Bulb {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    int colour = 0;
    float phase = 0.0f;  // 0 - 1
};

// 3.0.25-beta.13 (the owner 9.12 «Зимние мелочи: сосульки по карнизам — поиск карнизов уже есть от гирлянд ... по идее
// надо»; [effects] season_icicles): icicles along the same eaves - one at the world's multiples of kIcicleStep along
// an eave (the same whichever face and frame finds them), kIcicleShare of the steps kept and each a little off its
// step (by its place), kIcicleShortest - kIcicleLongest long (most of them short, now and then a long one), as wide
// at its root as its length allows (kIcicleWidest at most); kMostIcicles at most
constexpr float kIcicleStep = 1.1f, kIcicleShare = 0.6f, kIcicleShortest = 0.5f, kIcicleLongest = 4.0f;
constexpr float kIcicleWidest = 0.8f;  // 3.0.25-beta.13's preview over a real frame: 0.45 read as rain streaks
constexpr size_t kMostIcicles = 16000;  // Prontera's some 8000 by its 2989 bulbs' eaves (5 units apart)

struct Icicle {
    float x = 0.0f, y = 0.0f, z = 0.0f;  // its root on the eave (the world's y down: its tip at y + length)
    float length = 1.0f, width = 0.2f;
    float phase = 0.0f;  // 0 - 1: its glint's
};

// a plant's model by its file (cp949, as the .rsw names it): the trees' and the flowers' folder, a tree, a flower, a
// bush, a vine, leaves... - their leaves' lower edges look like eaves (the real towns: Prontera's 24865 bulbs, 17440
// of them on its trees); none on them
bool plantModel(const std::string& file);
// 3.0.27-beta.56 (core/ring_stands): of those a tree, a bush, leaves, flowers themselves - not a thing of wood
// (나무다리 a wooden bridge, 나무판 a plank: the same letters)
bool leafModel(const std::string& file);

// the ground's height (y) under x, z; false: not known there (no bulbs)
using Ground = std::function<bool(float x, float z, float& y)>;

class Finder {
public:
    explicit Finder(size_t most = kMostBulbs, size_t mostIcicles = kMostIcicles)
        : most_(most), mostIcicles_(mostIcicles) {}
    void reset();  // a new map
    // one draw's triangles in the world, 9 floats each - the bulbs and the icicles on its eaves added (each to its
    // bound)
    void noteDraw(const std::vector<float>& corners, const Ground& ground);
    const std::vector<Bulb>& bulbs() const { return bulbs_; }
    const std::vector<Icicle>& icicles() const { return icicles_; }  // 3.0.25-beta.13

private:
    size_t most_, mostIcicles_;
    std::vector<Bulb> bulbs_;
    std::vector<Icicle> icicles_;
    std::unordered_set<uint64_t> seen_;  // the bulbs' keys: their step along the edge, its line, its height, its way
    std::unordered_set<uint64_t> seenIcicles_;  // the icicles' by their steps
};

}  // namespace uagfx::garlands
