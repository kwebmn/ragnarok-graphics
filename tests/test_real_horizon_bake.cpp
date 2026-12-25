// 3.0.24-beta.58 (docs/superpowers/plans/2026-11-28-real-horizon.md, task 5): the real horizon's bake from the game's
// files - each neighbour where the sheet puts it (east at u 0, north at u 0.25), one with no files skipped, the land
// under the gaps in this map's own colour, a stop between neighbours, the same bytes whatever the threads
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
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

// 3.0.27-beta.47: a w x h ground of the one texture `tex`, its height by its corners' column and row (0..w, 0..h)
std::string gndHigh(int w, int h, const std::function<float(int, int)>& heightAt, const std::string& tex) {
    std::string s = gndOf(w, h, 0.0f, tex);
    const size_t cells = s.size() - size_t(w) * size_t(h) * 28;  // four heights, three surfaces a cell
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i)
            for (int k = 0; k < 4; ++k) {
                const float y = heightAt(i + (k & 1), j + (k >> 1));
                std::memcpy(&s[cells + size_t(j * w + i) * 28 + size_t(k) * 4], &y, sizeof y);
            }
    return s;
}

// 3.0.27-beta.47: a world file (2.1): its water's level, one model `file` at x, y, z (none: no model)
std::string rswOf(float water, const std::string& file = "", float x = 0, float y = 0, float z = 0, int kind = 0) {
    std::string s = "GRSW";
    s += char(2), s += char(1);
    s.append(160, char(0));
    put<float>(s, water), put<int32_t>(s, kind);
    for (int k = 0; k < 3; ++k) put<float>(s, 1.0f);
    put<int32_t>(s, 0);                        // the water's animation
    put<int32_t>(s, 45), put<int32_t>(s, 45);  // the light's angles
    for (int k = 0; k < 7; ++k) put<float>(s, 1.0f);
    s.append(16, char(0));  // the ground's box
    put<int32_t>(s, file.empty() ? 0 : 1);
    if (file.empty()) return s;
    put<int32_t>(s, 1);
    s.append(52, char(0));
    std::string name = file;
    name.resize(160, char(0));
    s += name;
    for (const float v : {x, y, z, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f}) put<float>(s, v);
    return s;
}

// 3.0.27-beta.47: a model file (1.4): a sheet of the one texture `tex` across z, `wide` x `high`, seen from both sides
std::string rsmSheet(float wide, float high, const std::string& tex) {
    const auto named = [](std::string n) {
        n.resize(40, char(0));
        return n;
    };
    std::string s = "GRSM";
    s += char(1), s += char(4);
    s.append(8 + 1 + 16, char(0));
    put<int32_t>(s, 1);
    s += named(tex) + named("a");
    put<int32_t>(s, 1);
    s += named("a") + named("");
    put<int32_t>(s, 1), put<int32_t>(s, 0);
    for (int k = 0; k < 9; ++k) put<float>(s, k % 4 == 0 ? 1.0f : 0.0f);  // its matrix
    for (int k = 0; k < 6; ++k) put<float>(s, 0.0f);                      // its offset, its place
    for (const float v : {0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f}) put<float>(s, v);  // its turn, its scale
    put<int32_t>(s, 4);
    for (const float y : {-high, 0.0f})
        for (const float z : {-0.5f * wide, 0.5f * wide}) put<float>(s, 0.0f), put<float>(s, y), put<float>(s, z);
    put<int32_t>(s, 1), put<uint32_t>(s, 0xFFFFFFFFu), put<float>(s, 0.5f), put<float>(s, 0.5f);
    put<int32_t>(s, 2);
    for (const auto& f : {std::array<uint16_t, 3>{0, 1, 2}, std::array<uint16_t, 3>{1, 3, 2}}) {
        for (const uint16_t v : f) put<uint16_t>(s, v);
        s.append(6 + 2 + 2, char(0));
        put<int32_t>(s, 1), put<int32_t>(s, 0);
    }
    put<int32_t>(s, 0);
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

// 8 x 8 of one colour, #5080C0, a real .jpg as the game's water pictures are (PIL, quality 95)
const uint8_t kWaterJpeg[] = {
    0xff, 0xd8, 0xff, 0xe0, 0x00, 0x10, 0x4a, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01, 0x00, 0x01,
    0x00, 0x00, 0xff, 0xdb, 0x00, 0x43, 0x00, 0x02, 0x01, 0x01, 0x01, 0x01, 0x01, 0x02, 0x01, 0x01, 0x01, 0x02,
    0x02, 0x02, 0x02, 0x02, 0x04, 0x03, 0x02, 0x02, 0x02, 0x02, 0x05, 0x04, 0x04, 0x03, 0x04, 0x06, 0x05, 0x06,
    0x06, 0x06, 0x05, 0x06, 0x06, 0x06, 0x07, 0x09, 0x08, 0x06, 0x07, 0x09, 0x07, 0x06, 0x06, 0x08, 0x0b, 0x08,
    0x09, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x06, 0x08, 0x0b, 0x0c, 0x0b, 0x0a, 0x0c, 0x09, 0x0a, 0x0a, 0x0a, 0xff,
    0xdb, 0x00, 0x43, 0x01, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x05, 0x03, 0x03, 0x05, 0x0a, 0x07, 0x06, 0x07,
    0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a,
    0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a,
    0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0xff, 0xc0, 0x00, 0x11,
    0x08, 0x00, 0x08, 0x00, 0x08, 0x03, 0x01, 0x11, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11, 0x01, 0xff, 0xc4, 0x00,
    0x14, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x05, 0xff, 0xc4, 0x00, 0x14, 0x10, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xc4, 0x00, 0x15, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0x08, 0xff, 0xc4, 0x00, 0x14, 0x11, 0x01, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xda, 0x00, 0x0c,
    0x03, 0x01, 0x00, 0x02, 0x11, 0x03, 0x11, 0x00, 0x3f, 0x00, 0x0d, 0x50, 0x02, 0xdf, 0xff, 0xd9,
};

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

// ... its red field with a ridge 300 high across it
World ridged() {
    World w = world();
    w.files["data\\east_fild01.gnd"] =
        gndHigh(100, 100, [](int, int j) { return j >= 40 && j <= 60 ? -300.0f : 0.0f; }, "r.bmp");
    return w;
}

BakeAsk askOf() {
    BakeAsk a;
    a.map = "here";
    a.w = 1024, a.h = 448;
    a.haze = 2.6e-5f;
    return a;
}

const uint8_t* at(const Strip& s, float u, float rise) {
    const int x = int(u * float(s.w)) % s.w, y = int(horizon::rowOfRise(rise) * float(s.h));
    return &s.land[(size_t(y) * size_t(s.w) + size_t(x)) * 4];
}

bool red(const uint8_t* t) { return t[3] == 255 && t[0] > 3 * t[1] && t[0] > 3 * t[2]; }
bool sea(const uint8_t* t) { return t[3] == 255 && t[2] > t[1] && t[1] > t[0]; }  // the far water's colour

// 3.0.27-beta.47: the columns from `from` on, `count` of them, with land over bare sky
int floating(const Strip& s, int from, int count) {
    int columns = 0;
    for (int d = 0; d < count; ++d) {
        const int x = (from + d + s.w) % s.w;
        bool land = false, over = false, hit = false;
        for (int y = s.h - 1; y >= 0; --y) {
            const uint8_t a = s.land[(size_t(y) * size_t(s.w) + size_t(x)) * 4 + 3];
            hit = hit || (a >= 252 && over);
            land = land || a >= 252;
            over = over || (a <= 2 && land);
        }
        columns += hit ? 1 : 0;
    }
    return columns;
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
    const uint8_t* west = at(s, 0.5f, -0.03f);
    CHECK(west[3] == 255 && west[1] > 2 * west[0] && west[1] > 2 * west[2]);  // the land under: this map's green
    // 3.0.27-beta.52: past the red field its own colour goes on, not this map's (from the horizon to the field's rows)
    const uint8_t* past = at(s, 0.0f, -0.0055f);
    CHECK(past[3] == 255 && past[0] > 3 * past[1]);
    CHECK_EQ(int(at(s, 0.0f, 0.05f)[3]), 0);  // flat: nothing over the horizon
    CHECK_EQ(int(at(s, 0.75f, 0.05f)[3]), 0);
}

// 3.0.27-beta.63 (F154; comodo on the horizon of um_fild04: a black slab): what wears the black quarter of a dungeon's
// picture is the makers' filler here too - none of it drawn; the picture's other parts are
TEST(real_horizon_bake_a_dungeon_s_black_quarter_is_no_land) {
    for (const float from : {0.0f, 0.75f}) {
        World w = ridged();
        const std::string dungeon = "gp-lostdun_g03.bmp";
        std::string ridge =
            gndHigh(100, 100, [](int, int j) { return j >= 40 && j <= 60 ? -300.0f : 0.0f; }, dungeon);
        const size_t uv = ridge.size() - 100 * 100 * 28 - 40;  // its one surface's
        for (size_t k = 0; k < 8; ++k) std::memcpy(&ridge[uv + k * 4], &from, sizeof from);
        w.files["data\\east_fild01.gnd"] = ridge;
        w.files["data\\texture\\" + dungeon] = bmpOf(0xFFC03020u);
        w.files["data\\texture\\BACKSIDE.BMP"] = bmpOf(0xFF000000u);
        Strip s;
        BakeStats st;
        CHECK(bake(w.sheet, askOf(), w.reader(), nullptr, nullptr, s, st));
        CHECK_EQ(at(s, 0.0f, 0.05f)[3] != 0, from < 0.5f);
    }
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
    const World w = ridged();
    BakeAsk a = askOf();
    Strip s;
    BakeStats st;
    bake(w.sheet, a, w.reader(), nullptr, nullptr, s, st);
    CHECK(red(at(s, 0.0f, 0.12f)));  // the field's ridge
    a.nearCut = 2500.0f;
    bake(w.sheet, a, w.reader(), nullptr, nullptr, s, st);
    CHECK_EQ(int(at(s, 0.0f, 0.12f)[3]), 0);  // the field gone with its ridge
    CHECK(at(s, 0.0f, -0.015f)[3] > 200);     // the land under
}

// 3.0.24-beta.82 (the desktop check 29.11, morocc looking south: thin dark lines and a floating slab of moc_fild12 over
// the horizon - the part of a near ring's field past the cut's box, left in the strip unbent over the bent 3D world):
// with the near ring drawn in 3D its fields (one step on the sheet) left out of the strip whole, however small the cut
TEST(real_horizon_bake_near_ring_whole) {
    const World w = ridged();
    BakeAsk a = askOf();
    a.nearCut = 100.0f;  // the east field lies wholly past the cut's box
    Strip s;
    BakeStats st;
    bake(w.sheet, a, w.reader(), nullptr, nullptr, s, st);
    CHECK_EQ(int(at(s, 0.0f, 0.12f)[3]), 0);  // no ridge of the field's
    CHECK(at(s, 0.0f, -0.015f)[3] > 200);     // the land under
    CHECK_EQ(st.read, 0);  // both fields of the near ring left unread
}

// 3.0.27-beta.47 (TestHD 22.12: over the horizon west of ein_fild04 and north of Rachel pale slabs of rock hung in the
// air): high ground that runs on to its tile's edge is cut off there in the air, and one looks under it at bare sky -
// a ridge across the whole field, seen from its end; its edges go down to the land under the gaps
TEST(real_horizon_bake_no_land_over_sky) {
    const World w = ridged();
    Strip s;
    BakeStats st;
    CHECK(bake(w.sheet, askOf(), w.reader(), nullptr, nullptr, s, st));
    CHECK_EQ(floating(s, -20, 41), 0);  // the field in all of them
    for (const float u : {0.0f, 0.003f, 0.997f}) CHECK(red(at(s, u, 0.12f)));  // the ridge as high as it was
}

// ... its models with the ground under them: a tall one three cells in from that edge stands on the slope's foot
TEST(real_horizon_bake_models_down_with_the_ground) {
    World w = world();
    const auto plateau = [](int i, int) { return i <= 30 ? -300.0f : (i < 40 ? -30.0f * float(40 - i) : 0.0f); };
    w.files["data\\east_fild01.gnd"] = gndHigh(100, 100, plateau, "r.bmp");
    w.files["data\\east_fild01.rsw"] = rswOf(5000.0f, "sheet.rsm", -470.0f, -300.0f, 0.0f);
    w.files["data\\model\\sheet.rsm"] = rsmSheet(80.0f, 100.0f, "b.bmp");
    Strip s;
    BakeStats st;
    CHECK(bake(w.sheet, askOf(), w.reader(), nullptr, nullptr, s, st));
    // the sheet 1530 from the eye: 100 high, its foot about 28 over the level (the eye 30)
    int low = 0, high = 0;
    const int split = int(horizon::rowOfRise(0.09f) * float(s.h));
    for (int y = 0; y < s.h; ++y) {
        const uint8_t* t = &s.land[size_t(y) * size_t(s.w) * 4];
        if (t[3] > 200 && t[2] > 3 * t[0]) ++(y > split ? low : high);  // blue
    }
    CHECK(low > 5);
    CHECK_EQ(high, 0);
}

// ... and two of the strip's maps side by side stay one land over their seam: no notch in the skyline along it
TEST(real_horizon_bake_seams_between_the_far_maps) {
    World w = world();
    w.sheet.world = {{"here", 58, 58, 58, 58}, {"east_fild01", 116, 29, 58, 58}, {"north_fild02", 116, 87, 58, 58}};
    // the seam runs from the eye to the east; a plateau 90 cells wide on each side of it, the rest at the level. Side
    // by side, and 4 cells apart (the tiles are not all of one size)
    for (const int rows : {200, 196}) {
        w.files["data\\east_fild01.gnd"] =
            gndHigh(200, rows, [](int, int j) { return j <= 90 ? -300.0f : 0.0f; }, "r.bmp");
        w.files["data\\north_fild02.gnd"] =
            gndHigh(200, rows, [rows](int, int j) { return j >= rows - 90 ? -300.0f : 0.0f; }, "r.bmp");
        Strip s;
        BakeStats st;
        CHECK(bake(w.sheet, askOf(), w.reader(), nullptr, nullptr, s, st));
        CHECK_EQ(st.read, 2);
        for (const float u : {0.0f, 0.01f, 0.99f}) CHECK(red(at(s, u, 0.15f)));
    }
}

// ... and a river in high land ends where its bed comes down: its water would hang over the slope
TEST(real_horizon_bake_no_water_over_the_slope) {
    World w = world();
    w.files["data\\here.gnd"] = gndHigh(40, 40, [](int i, int) { return i >= 34 ? 0.0f : -200.0f; }, "g.bmp");
    w.files["data\\east_fild01.gnd"] =
        gndHigh(100, 100, [](int, int j) { return j >= 40 && j <= 60 ? 0.0f : -40.0f; }, "r.bmp");
    w.files["data\\east_fild01.rsw"] = rswOf(-20.0f);
    Strip s;
    BakeStats st;
    CHECK(bake(w.sheet, askOf(), w.reader(), nullptr, nullptr, s, st));
    CHECK(sea(at(s, 0.0f, -0.025f)));  // the river 50 under the eye, 2000 off
    CHECK(red(at(s, 0.0f, -0.032f)));  // the slope down from it at the field's edge, 1500 off
}

// 3.0.27-beta.47 (alb2trea's strip: the sea a band seven degrees up over the horizon, the shores of the mainland under
// it): on a sea's map - its ground's median its bed - the eye stands over what stands over the water, the lands round
// it at that level
TEST(real_horizon_bake_the_eye_over_the_sea) {
    World w = world();
    w.files.erase("data\\north_fild02.gnd");
    w.files["data\\here.gnd"] = gndHigh(40, 40, [](int i, int) { return i > 26 ? 0.0f : 80.0f; }, "g.bmp");
    w.files["data\\here.rsw"] = rswOf(45.0f);
    Strip s;
    BakeStats st;
    CHECK(bake(w.sheet, askOf(), w.reader(), nullptr, nullptr, s, st));
    for (const float u : {0.4f, 0.5f, 0.6f}) {  // the open sea in the west: under the horizon
        CHECK_EQ(int(at(s, u, 0.005f)[3]), 0);
        CHECK(sea(at(s, u, -0.03f)));
    }
    CHECK(red(at(s, 0.0f, -0.016f)));  // the field 30 under the eye, as if on the island
}

// 3.0.27-beta.47: a sea's map beside one whose own water lies hidden deep under its ground (346 under mjolnir_04): its
// sea at the lowlands' level there, not in a pit under them
TEST(real_horizon_bake_the_sea_by_a_map_with_none) {
    World w = world();
    w.sheet.world = {{"here", 116, 58, 58, 58}, {"east_fild01", 174, 58, 58, 58}, {"north_fild02", 232, 58, 58, 58}};
    w.files["data\\here.rsw"] = rswOf(200.0f);
    w.files["data\\east_fild01.gnd"] = gndOf(100, 100, 80.0f, "r.bmp");  // the sea's bed, its water 35 over it
    w.files["data\\east_fild01.rsw"] = rswOf(45.0f);
    Strip s;
    BakeStats st;
    CHECK(bake(w.sheet, askOf(), w.reader(), nullptr, nullptr, s, st));
    CHECK_EQ(st.read, 2);
    CHECK(sea(at(s, 0.0f, -0.016f)));  // 32 under the eye, 2000 off
    CHECK_EQ(floating(s, 0, s.w), 0);  // nor a slit between it and the land past it
}

// 3.0.27-beta.48 (TestHD 22.12 at alb2trea looking south, Izlude looking east: over the open sea a flat olive strip of
// land along the horizon - the gaps by a land's map its land, however far out in the sea): where the world map's
// painting has its open sea (worldmap::openSea) the horizon has it too
TEST(real_horizon_bake_the_world_maps_open_sea) {
    World w = world();
    // alb2trea's tile, the open sea east and south of it; a land's map on it east, another on the mainland west
    w.sheet.w = 1396, w.sheet.h = 1009;
    w.sheet.world = {{"here", 1101, 907, 58, 58}, {"east_fild01", 1159, 907, 58, 58},
                     {"north_fild02", 1043, 907, 58, 58}};
    w.files["data\\north_fild02.gnd"] = gndOf(100, 100, 0.0f, "r.bmp");  // no blue land by the sea
    BakeAsk a = askOf();
    Strip s;
    BakeStats st;
    a.worldSea = false;
    CHECK(bake(w.sheet, a, w.reader(), nullptr, nullptr, s, st));
    const auto land = [](const uint8_t* t) { return t[3] == 255 && std::max(t[0], t[1]) > 2 * t[2]; };  // green, red
    CHECK(land(at(s, 0.0f, -0.006f)) && land(at(s, 0.75f, -0.006f)) && land(at(s, 0.5f, -0.006f)));
    a.worldSea = true;
    CHECK(bake(w.sheet, a, w.reader(), nullptr, nullptr, s, st));
    CHECK(sea(at(s, 0.0f, -0.006f)));   // past the east field, about 1130 cells off
    CHECK(sea(at(s, 0.75f, -0.006f)));  // south: off the painting its edge's
    CHECK(sea(at(s, 0.75f, -0.02f)));
    CHECK(land(at(s, 0.5f, -0.006f)));  // west the mainland, 933 of its pixels
    CHECK(red(at(s, 0.0f, -0.015f)));   // the maps' own ground over it
    // an island's map in it (tur_dun01 from Alberta: a green round of land about it on the sea) - its makers' dry frame
    // two cells round it, its bed past that: none of the land the sea is kept off
    World isle = w;
    isle.sheet.world = {{"here", 1101, 907, 58, 58}, {"isle_dun01", 1190, 907, 58, 58},
                        {"north_fild02", 1043, 907, 58, 58}};
    std::string frame = gndTwo(100, 100, "none.bmp", "backside.bmp", 2);  // no colour of its own to give the land
    const size_t cells = frame.size() - 100 * 100 * 28;
    for (int j = 0; j < 100; ++j)
        for (int i = 0; i < 100; ++i)
            for (int k = 0; k < 4; ++k) {
                const int in = std::min({i, j, 99 - i, 99 - j});
                const float y = in < 2 ? -60.0f : in < 40 ? 80.0f : 0.0f;  // the frame, the sea's bed, the island
                std::memcpy(&frame[cells + size_t(j * 100 + i) * 28 + size_t(k) * 4], &y, sizeof y);
            }
    isle.files["data\\isle_dun01.gnd"] = frame;
    isle.files["data\\isle_dun01.rsw"] = rswOf(45.0f);
    isle.files["data\\texture\\backside.bmp"] = bmpOf(0xFF000000u);
    CHECK(bake(isle.sheet, a, isle.reader(), nullptr, nullptr, s, st));
    CHECK_EQ(st.read, 2);
    int shore = 0;  // the columns by the island, all the rows from the near sea to the far: the land under, green
    for (int x = -60; x <= 60; ++x)
        for (float rise = -0.02f; rise < -0.004f; rise += 0.0005f) {
            const uint8_t* t = at(s, float((x + s.w) % s.w) / float(s.w), rise);
            shore += t[3] == 255 && t[1] > 2 * t[0] && t[1] > 2 * t[2] ? 1 : 0;
        }
    CHECK_EQ(shore, 0);
    // inland none of it, wherever one looks
    w.sheet.world = {{"here", 780, 500, 58, 58}, {"east_fild01", 838, 500, 58, 58}, {"north_fild02", 780, 442, 58, 58}};
    CHECK(bake(w.sheet, a, w.reader(), nullptr, nullptr, s, st));
    for (const float u : {0.1f, 0.4f, 0.5f, 0.6f, 0.75f}) CHECK(land(at(s, u, -0.012f)));
}

// 3.0.27-beta.58 (yuno_fild01 looking north east to south east: between the end of the drawn sea and the painted one
// a brown band - the drawn one 145 lower out there than our lake, the strip's lowest rows seen over it): with the
// near ring in 3D what lies in under the strip's far land is, whichever way one looks, what there is where the land
// drawn in 3D ends, down to the lowest row, with which the sky pass goes on - no land for a sea there, no one mean of
// the round
TEST(real_horizon_bake_what_is_there_where_the_drawn_land_ends) {
    World w = world();
    // alb2trea's tile, the open sea east and south of it; a land's map on it east, two on the mainland west
    w.sheet.w = 1396, w.sheet.h = 1009;
    w.sheet.world = {{"here", 1101, 907, 58, 58},
                     {"east_fild01", 1159, 907, 58, 58},
                     {"north_fild02", 1043, 907, 58, 58},
                     {"far_fild03", 985, 907, 58, 58}};
    w.files["data\\north_fild02.gnd"] = gndOf(100, 100, 0.0f, "r.bmp");  // no blue land by the sea
    w.files["data\\far_fild03.gnd"] = gndOf(100, 100, 0.0f, "r.bmp");
    BakeAsk a = askOf();
    a.nearCut = 2300.0f;
    Strip s;
    BakeStats st;
    CHECK(bake(w.sheet, a, w.reader(), nullptr, nullptr, s, st));
    CHECK_EQ(st.read, 1);  // the far one; the others in 3D
    const float lowest = horizon::riseOfRow((float(s.h) - 0.5f) / float(s.h));
    for (const float rise : {-0.01f, -0.02f, -0.035f, lowest}) {
        CHECK(sea(at(s, 0.0f, rise)));
        CHECK(sea(at(s, 0.75f, rise)));
        const uint8_t* west = at(s, 0.5f, rise);
        CHECK(west[3] == 255 && std::max(west[0], west[1]) > 2 * west[2]);  // the mainland
    }
    int coasts = 0, stripes = 0;  // along the lowest row: two or four coasts, each side of them one smooth colour
    const auto low = [&](int x) { return at(s, (float((x + s.w) % s.w) + 0.5f) / float(s.w), lowest); };
    const auto marked = [&s](const uint8_t* t) { return s.light[size_t(t - s.land.data()) + 2] > 191; };  // the sea's
    for (int x = 0; x < s.w; ++x) {
        coasts += marked(low(x)) != marked(low(x + 1)) ? 1 : 0;
        bool coast = false;  // by one the row is softened along
        for (int d = -3; d <= 3; ++d) coast = coast || marked(low(x + d)) != marked(low(x + d + 1));
        for (int k = 0; k < 3 && !coast; ++k) stripes += std::abs(int(low(x)[k]) - int(low(x + 1)[k])) > 3 ? 1 : 0;
    }
    CHECK(coasts == 2 || coasts == 4);
    CHECK_EQ(stripes, 0);
    // told what the 3D shows there (outskirts::Options::end), that: the sea north alone, whatever the maps round it
    // are
    a.end.assign(1024, 0);
    std::fill(a.end.begin() + 200, a.end.begin() + 312, uint8_t(1));
    CHECK(bake(w.sheet, a, w.reader(), nullptr, nullptr, s, st));
    for (const float rise : {-0.02f, -0.035f, lowest}) {
        CHECK(sea(at(s, 0.25f, rise)));
        for (const float u : {0.0f, 0.5f, 0.75f}) {
            const uint8_t* t = at(s, u, rise);
            CHECK(t[3] == 255 && !sea(t));
        }
    }
    CHECK(sea(at(s, 0.0f, -0.006f)));  // past it as before
    // 3.0.27-beta.58 (moc_fild12's south west, glast_01's north east: the sea cut off from the land by an upright
    // edge from the drawn land's end up to the far land): its coast goes away slanting - where the 3D has it at the
    // far end of those rows, out to where it is seen from the map's far corner in the lowest one
    const auto coastAt = [&](float rise) {
        for (int x = s.w / 4; x > 0; --x)
            if (!marked(at(s, (float(x) + 0.5f) / float(s.w), rise))) return float(x) / float(s.w);
        return 0.0f;
    };
    const float ends = 200.0f / 1024.0f, corner = std::asin(std::hypot(200.0f, 200.0f) / 3400.0f) / 6.2831853f;
    CHECK(std::fabs(coastAt(-0.0095f) - ends) < 0.006f);
    CHECK(std::fabs(coastAt(horizon::kRiseLow) - (ends - corner)) < 0.003f);
    // 3.0.27-beta.59 (ve_fild06's south west, ve_fild05's south east: the drawn land ends far lower, and under that
    // row an upright edge again): and on as quickly in the rows under it
    CHECK(std::fabs(coastAt(-0.093f) - (ends - 2.0f * corner)) < 0.004f);
    float last = coastAt(-0.0095f);
    int upright = 0;
    for (const float rise : {-0.018f, -0.034f, -0.05f, -0.08f, -0.11f, lowest}) {
        const float now = coastAt(rise);
        upright += now > last - (rise < -0.02f ? 0.003f : 0.0015f) ? 1 : 0, last = now;
    }
    CHECK_EQ(upright, 0);
    // and in bends, no straight line as by a ruler
    const float from = coastAt(-0.0095f), slope = (coastAt(lowest) - from) / (lowest + 0.0095f);
    float most = 0.0f, least = 0.0f;
    for (float rise = -0.012f; rise > lowest; rise -= 0.002f) {
        const float off = coastAt(rise) - from - slope * (rise + 0.0095f);
        most = std::max(most, off), least = std::min(least, off);
    }
    CHECK(most - least > 0.002f);
    CHECK(most - least < 0.012f);
    a.worldSea = false;  // the seas of the world map's painting off, no sea's map round it: what the 3D shows still
    CHECK(bake(w.sheet, a, w.reader(), nullptr, nullptr, s, st));
    CHECK(sea(at(s, 0.25f, -0.035f)) && sea(at(s, 0.25f, lowest)) && !sea(at(s, 0.5f, lowest)));
}

// 3.0.27-beta.51 (TestHD 22.12: the drawn sea dark blue, the strip's past it a bright teal band under the sky): the
// strip's sea in the map's own water's picture's colour - its kind's, one with no pictures of its own the kind modulo 6
// (as the game reads them) -, a far map's water in its own
TEST(real_horizon_bake_the_waters_own_colour) {
    const std::string water = "data\\texture\\\xBF\xF6\xC5\xCD\\water";
    World w = world();
    w.files.erase("data\\north_fild02.gnd");
    w.files["data\\here.gnd"] = gndHigh(40, 40, [](int i, int) { return i > 26 ? 0.0f : 80.0f; }, "g.bmp");
    w.files[water + "300.jpg"].assign(kWaterJpeg, kWaterJpeg + sizeof kWaterJpeg);  // #5080C0, a real .jpg
    w.files[water + "100.jpg"] = bmpOf(0xFFC08050u);
    const auto near = [](const uint8_t* t, int r, int g, int b) {
        return t[3] == 255 && std::abs(t[0] - r) <= 1 && std::abs(t[1] - g) <= 1 && std::abs(t[2] - b) <= 1;
    };
    Strip s;
    BakeStats st;
    for (const int kind : {3, 9}) {
        w.files["data\\here.rsw"] = rswOf(45.0f, "", 0, 0, 0, kind);
        CHECK(bake(w.sheet, askOf(), w.reader(), nullptr, nullptr, s, st));
        // 0.16 of its colour in linear light
        for (const float u : {0.4f, 0.5f, 0.6f}) CHECK(near(at(s, u, -0.03f), 4, 10, 23));
    }
    // the east field a sea too, its water of the kind 1
    w.files["data\\east_fild01.gnd"] = gndOf(100, 100, 80.0f, "r.bmp");
    w.files["data\\east_fild01.rsw"] = rswOf(45.0f, "", 0, 0, 0, 1);
    CHECK(bake(w.sheet, askOf(), w.reader(), nullptr, nullptr, s, st));
    CHECK(near(at(s, 0.0f, -0.035f), 23, 10, 4));
    CHECK(near(at(s, 0.5f, -0.03f), 4, 10, 23));
    // a dry map by a sea: the open sea in the sea's map's colour, not the dry one's kind's
    w.files["data\\here.gnd"] = gndOf(40, 40, 0.0f, "g.bmp");
    w.files["data\\here.rsw"] = rswOf(400.0f, "", 0, 0, 0, 3);
    w.sheet.world = {{"here", 116, 58, 58, 58}, {"east_fild01", 174, 58, 58, 58}};
    CHECK(bake(w.sheet, askOf(), w.reader(), nullptr, nullptr, s, st));
    CHECK(near(at(s, 0.0f, -0.006f), 23, 10, 4));
    // 3.0.27-beta.58 (yuno_fild09: a line along the horizon, the drawn sea grey, the painted one past it blue): with
    // the sea drawn in 3D past that dry map's edges its own water's - the one that sea is drawn with
    BakeAsk a = askOf();
    a.nearCut = 2300.0f;
    a.end.assign(1024, 0);
    std::fill(a.end.begin(), a.end.begin() + 100, uint8_t(1));
    w.sheet.world.push_back({"far_fild03", 0, 58, 58, 58});
    w.files["data\\far_fild03.gnd"] = gndOf(100, 100, 0.0f, "r.bmp");
    CHECK(bake(w.sheet, a, w.reader(), nullptr, nullptr, s, st));
    CHECK(near(at(s, 0.0f, -0.035f), 4, 10, 23));
    std::fill(a.end.begin(), a.end.end(), uint8_t(0));  // none drawn: the nearest sea's map's as before
    CHECK(bake(w.sheet, a, w.reader(), nullptr, nullptr, s, st));
    CHECK(near(at(s, 0.0f, -0.006f), 23, 10, 4));
}

// 3.0.27-beta.51 (Nameless Island: an olive line along its horizon - its sea's bed's colour): the land past a map in
// the colour of its ground over its water
TEST(real_horizon_bake_the_land_not_in_the_beds_colour) {
    World w = world();
    w.files.erase("data\\north_fild02.gnd");
    std::string isle = gndTwo(40, 40, "g.bmp", "c.bmp", 8);  // green, a grey bed eight cells wide round it
    const size_t cells = isle.size() - 40 * 40 * 28;
    for (int j = 0; j < 40; ++j)
        for (int i = 0; i < 40; ++i)
            for (int k = 0; k < 4; ++k) {
                const float y = std::min({i, j, 39 - i, 39 - j}) < 8 ? 80.0f : 0.0f;
                std::memcpy(&isle[cells + size_t(j * 40 + i) * 28 + size_t(k) * 4], &y, sizeof y);
            }
    w.files["data\\here.gnd"] = isle;
    w.files["data\\here.rsw"] = rswOf(45.0f);
    w.files["data\\texture\\c.bmp"] = bmpOf(0xFF909090u);
    w.files.erase("data\\texture\\r.bmp");  // 3.0.27-beta.52: the field's own colour not known - this map's past it
    Strip s;
    BakeStats st;
    CHECK(bake(w.sheet, askOf(), w.reader(), nullptr, nullptr, s, st));
    const uint8_t* far = at(s, 0.0f, -0.009f);  // past the field
    CHECK(far[3] == 255 && far[1] > 2 * far[0] && far[1] > 2 * far[2]);
}

// 3.0.27-beta.48 (Moscovia, Odin's temples: the land along their horizon all but black): the makers paint a map's
// ground dark by its edge - the land past it its ground's own colour, as the land past the ring in 3D has it
TEST(real_horizon_bake_the_makers_dark_paint_at_the_edge) {
    World w = world();
    const BakeAsk a = askOf();
    Strip s;
    BakeStats st;
    CHECK(bake(w.sheet, a, w.reader(), nullptr, nullptr, s, st));
    const std::array<int, 3> usual = {at(s, 0.5f, -0.02f)[0], at(s, 0.5f, -0.02f)[1], at(s, 0.5f, -0.02f)[2]};
    CHECK(usual[1] > 60);
    std::string dark = gndTwo(40, 40, "g.bmp", "g.bmp", 13);  // the outer 13 cells of its one picture in #202020
    const size_t colour = dark.size() - 40 * 40 * 28 - 4;
    for (size_t k = 0; k < 3; ++k) dark[colour + k] = char(0x20);
    w.files["data\\here.gnd"] = dark;
    CHECK(bake(w.sheet, a, w.reader(), nullptr, nullptr, s, st));
    for (size_t k = 0; k < 3; ++k) CHECK(std::abs(int(at(s, 0.5f, -0.02f)[k]) - usual[k]) <= 2);
    // a map painted dark all over: its picture's own colour
    w.files["data\\here.gnd"] = gndTwo(40, 40, "g.bmp", "g.bmp", 20);
    for (size_t k = 0; k < 3; ++k) w.files["data\\here.gnd"][colour + k] = char(0x20);
    CHECK(bake(w.sheet, a, w.reader(), nullptr, nullptr, s, st));
    for (size_t k = 0; k < 3; ++k) CHECK(std::abs(int(at(s, 0.5f, -0.02f)[k]) - usual[k]) <= 2);
    // 3.0.27-beta.51 (ra_fild02 looking west, TestHD 22.12: a pale grey band along the horizon over its orange sand -
    // the stone slabs' picture its makers painted black): the picture under the paint none of the land's
    w.files["data\\texture\\c.bmp"] = bmpOf(0xFF909090u);
    for (const int border : {13, 10}) {  // all of its edge painted; a strip two cells wide inside it left
        w.files["data\\here.gnd"] = gndTwo(40, 40, "g.bmp", "c.bmp", border);
        for (size_t k = 0; k < 3; ++k) w.files["data\\here.gnd"][colour + k] = char(0x20);
        CHECK(bake(w.sheet, a, w.reader(), nullptr, nullptr, s, st));
        for (size_t k = 0; k < 3; ++k) CHECK(std::abs(int(at(s, 0.5f, -0.02f)[k]) - usual[k]) <= 2);
    }
}

// 3.0.27-beta.51 (ra_fild02 looking west, TestHD 22.12: the drawn sand (250, 207, 145), the strip's past it (216, 211,
// 185)): all the land of the strip in this map's own light, as the game lights its ground and the neighbours drawn in
// 3D - the sea in none; our land in its makers' colours of its cells, each colour by itself
TEST(real_horizon_bake_in_the_maps_own_light) {
    World w = world();
    w.files.erase("data\\north_fild02.gnd");
    w.files["data\\here.gnd"] = gndHigh(40, 40, [](int i, int) { return i > 26 ? 0.0f : 80.0f; }, "g.bmp");
    w.files["data\\here.rsw"] = rswOf(45.0f);
    w.files["data\\east_fild01.rsw"] = rswOf(400.0f);
    Strip s;
    BakeStats st;
    const auto texel = [&s](float u, float rise) {
        const uint8_t* t = at(s, u, rise);
        return std::array<int, 3>{t[0], t[1], t[2]};
    };
    CHECK(bake(w.sheet, askOf(), w.reader(), nullptr, nullptr, s, st));
    const std::array<int, 3> field = texel(0.0f, -0.035f), sea = texel(0.5f, -0.03f);
    // level ground lit 0.8, 0.6, 0.4 from 45 degrees: the diffuse, the ambient (the neighbour's own light not its own)
    const float light[6] = {0.70711f, 0.42426f, 0.42426f, 0.3f, 0.3f, 0.1f}, dark[6] = {};
    std::memcpy(&w.files["data\\here.rsw"][198], light, sizeof light);
    std::memcpy(&w.files["data\\east_fild01.rsw"][198], dark, sizeof dark);
    CHECK(bake(w.sheet, askOf(), w.reader(), nullptr, nullptr, s, st));
    const float by[3] = {0.64f, 0.36f, 0.16f};
    CHECK(field[0] > 60 && sea[2] > 5);
    for (size_t k = 0; k < 3; ++k) {
        CHECK(std::fabs(float(texel(0.0f, -0.035f)[k]) - float(field[k]) * by[k]) <= 1.0f);
        CHECK_EQ(texel(0.5f, -0.03f)[k], sea[k]);
    }
    // a dry map of ours, its cells coloured (255, 128, 64)
    w.files["data\\here.gnd"] = gndOf(40, 40, 0.0f, "g.bmp");
    w.files.erase("data\\here.rsw");
    CHECK(bake(w.sheet, askOf(), w.reader(), nullptr, nullptr, s, st));
    const std::array<int, 3> land = texel(0.5f, -0.02f);
    CHECK(land[1] > 60);
    std::string& ground = w.files["data\\here.gnd"];
    const size_t colour = ground.size() - 40 * 40 * 28 - 4;
    ground[colour] = 64, ground[colour + 1] = char(128);
    CHECK(bake(w.sheet, askOf(), w.reader(), nullptr, nullptr, s, st));
    const float own[3] = {1.0f, 0.252f, 0.063f};
    for (size_t k = 0; k < 3; ++k)
        CHECK(std::fabs(float(texel(0.5f, -0.02f)[k]) - float(land[k]) * own[k]) <= 1.0f);
}
