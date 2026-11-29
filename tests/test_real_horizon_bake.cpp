// 3.0.24-beta.58 (docs/superpowers/plans/2026-11-28-real-horizon.md, task 5): the real horizon's bake from the game's
// files - each neighbour where the sheet puts it (east at u 0, north at u 0.25), one with no files skipped, the land
// under the gaps in this map's own colour, a stop between neighbours, the same bytes whatever the threads
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "core/horizon.hpp"
#include "core/real_horizon_bake.hpp"
#include "real_horizon_pool.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::realhz;

namespace {

template <typename T>
void put(std::string& s, T v) {
    s.append(reinterpret_cast<const char*>(&v), sizeof v);
}

// a w x h ground (zoom 10) of the one texture `tex`, flat at height y, its lightmap lit
std::string gndOf(int w, int h, float y, const std::string& tex) {
    std::string s = "GRGN";
    s += char(1), s += char(7);
    put<int32_t>(s, w), put<int32_t>(s, h), put<float>(s, 10.0f);
    put<int32_t>(s, 1), put<int32_t>(s, 80);
    std::string name = tex;
    name.resize(80, '\0');
    s += name;
    put<int32_t>(s, 1), put<int32_t>(s, 8), put<int32_t>(s, 8), put<int32_t>(s, 1);
    s.append(64, char(255));
    s.append(192, char(0));
    put<int32_t>(s, 1);
    for (int k = 0; k < 8; ++k) put<float>(s, 0.0f);
    put<int16_t>(s, 0), put<uint16_t>(s, 0);
    s.append(4, char(255));
    for (int k = 0; k < w * h; ++k) {
        for (int q = 0; q < 4; ++q) put<float>(s, y);
        put<int32_t>(s, 0), put<int32_t>(s, -1), put<int32_t>(s, -1);
    }
    return s;
}

// a w x h ground (zoom 10), flat at 0: its cells within `border` of its edge in `edge`, the others in `inner`
std::string gndTwo(int w, int h, const std::string& inner, const std::string& edge, int border) {
    std::string s = "GRGN";
    s += char(1), s += char(7);
    put<int32_t>(s, w), put<int32_t>(s, h), put<float>(s, 10.0f);
    put<int32_t>(s, 2), put<int32_t>(s, 80);
    for (const std::string& tex : {inner, edge}) {
        std::string name = tex;
        name.resize(80, '\0');
        s += name;
    }
    put<int32_t>(s, 1), put<int32_t>(s, 8), put<int32_t>(s, 8), put<int32_t>(s, 1);
    s.append(64, char(255));
    s.append(192, char(0));
    put<int32_t>(s, 2);
    for (int16_t texture = 0; texture < 2; ++texture) {
        for (int k = 0; k < 8; ++k) put<float>(s, 0.0f);
        put<int16_t>(s, texture), put<uint16_t>(s, 0);
        s.append(4, char(255));
    }
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            for (int q = 0; q < 4; ++q) put<float>(s, 0.0f);
            const bool atEdge = i < border || j < border || i >= w - border || j >= h - border;
            put<int32_t>(s, atEdge ? 1 : 0), put<int32_t>(s, -1), put<int32_t>(s, -1);
        }
    return s;
}

// a 2 x 2 picture of one colour, 24 bits as the game's textures
std::string bmpOf(uint32_t argb) {
    std::string b(54 + 16, '\0');
    const auto le = [&b](size_t at, uint32_t v) {
        for (int i = 0; i < 4; ++i) b[at + size_t(i)] = char((v >> (8 * i)) & 0xFFu);
    };
    b[0] = 'B', b[1] = 'M';
    le(2, uint32_t(b.size())), le(10, 54), le(14, 40), le(18, 2), le(22, 2);
    b[26] = 1, b[28] = 24;
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 2; ++x) {
            const size_t at = 54 + size_t(y) * 8 + size_t(x) * 3;
            b[at] = char(argb & 255), b[at + 1] = char((argb >> 8) & 255), b[at + 2] = char((argb >> 16) & 255);
        }
    return b;
}

struct World {
    worldmap::Sheet sheet;
    std::map<std::string, std::string> files;
    ReadFile reader() const {
        return [this](const std::string& entry, std::vector<uint8_t>& out) {
            const auto it = files.find(entry);
            if (it == files.end()) return false;
            out.assign(it->second.begin(), it->second.end());
            return true;
        };
    }
};

// «here» in the middle; a field east and one north of it (red, blue); one west with no files
World world() {
    World w;
    w.sheet.w = w.sheet.h = 300;
    w.sheet.world = {{"here", 58, 58, 58, 58}, {"east_fild01", 116, 58, 58, 58}, {"north_fild02", 58, 0, 58, 58},
                     {"west_fild03", 0, 58, 58, 58}};
    w.files["data\\here.gnd"] = gndOf(40, 40, 0.0f, "g.bmp");
    w.files["data\\east_fild01.gnd"] = gndOf(100, 100, 0.0f, "r.bmp");
    w.files["data\\north_fild02.gnd"] = gndOf(100, 100, 0.0f, "b.bmp");
    w.files["data\\texture\\g.bmp"] = bmpOf(0xFF30A030u);
    w.files["data\\texture\\r.bmp"] = bmpOf(0xFFC03020u);
    w.files["data\\texture\\b.bmp"] = bmpOf(0xFF2040C0u);
    return w;
}

BakeAsk askOf() {
    BakeAsk a;
    a.map = "here";
    a.w = 1024, a.h = 384;
    a.haze = 2.6e-5f;
    return a;
}

const uint8_t* at(const Strip& s, float u, float rise) {
    const int x = int(u * float(s.w)) % s.w, y = int(horizon::rowOfRise(rise) * float(s.h));
    return &s.land[(size_t(y) * size_t(s.w) + size_t(x)) * 4];
}

}  // namespace

TEST(real_horizon_bake_neighbours) {
    const World w = world();
    Strip s;
    BakeStats st;
    CHECK(bake(w.sheet, askOf(), w.reader(), nullptr, nullptr, s, st));
    CHECK_EQ(st.neighbours, 3);
    CHECK_EQ(st.read, 2);  // the west one has no files
    const uint8_t* east = at(s, 0.0f, -0.015f);
    CHECK(east[3] == 255 && east[0] > 3 * east[1] && east[0] > 3 * east[2]);  // red
    const uint8_t* north = at(s, 0.25f, -0.015f);
    CHECK(north[3] == 255 && north[2] > 3 * north[0] && north[2] > north[1]);  // blue
    const uint8_t* west = at(s, 0.5f, -0.015f);
    CHECK(west[3] == 255 && west[1] > 2 * west[0] && west[1] > 2 * west[2]);  // the land under: this map's green
    CHECK_EQ(int(at(s, 0.0f, 0.05f)[3]), 0);  // flat: nothing over the horizon
    CHECK_EQ(int(at(s, 0.75f, 0.05f)[3]), 0);
}

TEST(real_horizon_bake_off_sheet_and_stop) {
    const World w = world();
    Strip s;
    BakeStats st;
    BakeAsk a = askOf();
    a.map = "nowhere";
    CHECK(!bake(w.sheet, a, w.reader(), nullptr, nullptr, s, st));
    CHECK_EQ(st.neighbours, 0);
    BakeStats st2;
    CHECK(!bake(w.sheet, askOf(), w.reader(), [] { return true; }, hostPool(2), s, st2));
    CHECK(st2.stopped);
}

TEST(real_horizon_bake_threads) {
    const World w = world();
    Strip a, b;
    BakeStats sa, sb;
    CHECK(bake(w.sheet, askOf(), w.reader(), nullptr, nullptr, a, sa));
    CHECK(bake(w.sheet, askOf(), w.reader(), nullptr, hostPool(4), b, sb));
    CHECK(a.land == b.land);
    CHECK(a.light == b.light);
}

// 3.0.24-beta.59 (the offline strip of Prontera: grey land under the horizon - its cobbles): the land under the gaps in
// the colour of this map's edge (a town's grass outside its walls), not of its most common ground
TEST(real_horizon_bake_land_by_the_edge) {
    World w = world();
    w.files["data\\here.gnd"] = gndTwo(80, 80, "c.bmp", "g.bmp", 10);  // grey cobbles inside, grass round them
    w.files["data\\texture\\c.bmp"] = bmpOf(0xFF909090u);
    Strip s;
    BakeStats st;
    CHECK(bake(w.sheet, askOf(), w.reader(), nullptr, nullptr, s, st));
    const uint8_t* west = at(s, 0.5f, -0.015f);  // no neighbour there: the land under
    CHECK(west[3] > 200 && west[1] > 2 * west[0] && west[1] > 2 * west[2]);  // green
}

// 3.0.24-beta.61 (the near ring): with the neighbours drawn in 3D up close the strip leaves out what lies within
// `nearCut` past this map (the ring draws it) - the east field gone from it, the land under in its place
TEST(real_horizon_bake_near_cut) {
    const World w = world();
    BakeAsk a = askOf();
    a.nearCut = 2500.0f;
    Strip s;
    BakeStats st;
    bake(w.sheet, a, w.reader(), nullptr, nullptr, s, st);
    const uint8_t* east = at(s, 0.0f, -0.015f);
    CHECK(east[3] > 200 && east[1] > 2 * east[0]);  // the land under (green), not the red field
}

// 3.0.24-beta.82 (the desktop check 29.11, morocc looking south: thin dark lines and a floating slab of moc_fild12 over
// the horizon - the part of a near ring's field past the cut's box, left in the strip unbent over the bent 3D world):
// with the near ring drawn in 3D its fields (one step on the sheet) left out of the strip whole, however small the cut
TEST(real_horizon_bake_near_ring_whole) {
    const World w = world();
    BakeAsk a = askOf();
    a.nearCut = 100.0f;  // the east field lies wholly past the cut's box
    Strip s;
    BakeStats st;
    bake(w.sheet, a, w.reader(), nullptr, nullptr, s, st);
    const uint8_t* east = at(s, 0.0f, -0.015f);
    CHECK(east[3] > 200 && east[1] > 2 * east[0]);  // the land under (green), not the red field
    CHECK_EQ(st.read, 0);  // both fields of the near ring left unread
}
