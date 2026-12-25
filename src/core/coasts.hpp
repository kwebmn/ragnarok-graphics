#pragma once
#include <cstdint>
#include <vector>

// 3.0.27-beta.63 (F155; the 180 rings from above: the land past the maps met the sea along dead straight lines, a
// dozen cells off the maps' edges and on the bisectors between them - 551 such shores of 40 cells and more on 140 of
// the rings): where the coast past the edges runs. The corners of the edges by that land are told, over the sea or
// under it: low land goes on from the dry ones into the sea in capes, the sea from its own into the land in bays, each
// as far as a noise lets it; and every corner's coast is told by a place aside of it, the further aside the further
// off the edges it lies
namespace uagfx::coasts {

enum class End : uint8_t {
    kDry,      // land over the sea's level there
    kNeither,  // a water of another level - a lake, a river -, or low ground no sea reaches: a bank between the two
    kSea,      // under the sea
};

// how far a cape or a bay goes, cells: kLeast to kMost off the edge it goes on from, in waves of kWave, no further
// than kSide of the way to the nearest corner of another kind
constexpr float kLeast = 2.0f, kMost = 50.0f, kWave = 58.0f, kSide = 0.7f;
constexpr float kPast = 14.0f;  // how far out past their shores they tell, at the most

class Field {
public:
    Field() = default;
    Field(int x0, int y0, int across, int down, uint32_t seed);  // over so many corners from (x0, y0) on
    void tell(int x, int y, End end);
    void spread();  // after the last of them; none told: empty
    bool empty() const { return off_[0].empty(); }
    float off(float x, float y) const;  // cells to the nearest of them all
    // cells in from the shore of the capes' land; less than 0 out in the sea, no less than -kPast
    float cape(float x, float y) const { return in(End::kDry, x, y); }
    float bay(float x, float y) const { return in(End::kSea, x, y); }  // of the bays' water alike
    // the place the coast is told by at one `off` cells off the edges: no more than three quarters of that aside
    void bend(float off, float& x, float& y) const;

private:
    float in(End from, float x, float y) const;
    float offOf(End end, float x, float y) const;
    int x0_ = 0, y0_ = 0, across_ = 0, down_ = 0;
    int wide_ = 0, deep_ = 0;    // places of the fields, kStep corners apart
    uint32_t seed_ = 0;
    bool told_ = false;
    std::vector<float> off_[3];  // cells to the nearest corner of each kind
};

}  // namespace uagfx::coasts
