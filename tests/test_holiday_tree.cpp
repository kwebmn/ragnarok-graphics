#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "core/holiday_tree.hpp"
#include "core/rsw.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.25-beta.6 (the owner 9.12 «делай все, все нравится» - the seasons page's 22; my call on its question 7: the tree
// in Prontera alone): Lutie's tree added to prontera.rsw as the game reads it, during the holiday

namespace {

void put(std::vector<uint8_t>& b, const void* p, size_t n) {
    const uint8_t* s = static_cast<const uint8_t*>(p);
    b.insert(b.end(), s, s + n);
}
template <typename T>
void put(std::vector<uint8_t>& b, T v) {
    put(b, &v, sizeof v);
}
void zeros(std::vector<uint8_t>& b, size_t n) { b.insert(b.end(), n, 0); }

// a map file as Prontera's: GRSW 2.1, a fountain, the quadtree's 1365 boxes (max, min, half, middle) over 1560 x
// 1960 units down to 6 levels, its ground at 0 to 1 and the fountain's 40 up
std::vector<uint8_t> prontera(uint8_t major = 2, uint8_t minor = 1, bool tree = true, float top = -40.0f) {
    std::vector<uint8_t> b;
    put(b, "GRSW", 4);
    put<uint8_t>(b, major);
    put<uint8_t>(b, minor);
    zeros(b, 40 * 4);                              // ini, gnd, gat, src
    for (float f : {0.0f, 0.0f, 1.0f, 2.0f, 0.5f}) put(b, f);  // water: level, type, height, speed, pitch
    put<int32_t>(b, 3);                            // its pictures' pace
    put<int32_t>(b, 45);                           // the light: longitude, latitude, diffuse, ambient, opacity
    put<int32_t>(b, 45);
    zeros(b, 6 * 4 + 4);
    zeros(b, 16);  // the ground's box
    put<int32_t>(b, 1);
    put<int32_t>(b, 1);  // the fountain
    zeros(b, 40);
    put<int32_t>(b, 2);
    put(b, 1.0f);
    put<int32_t>(b, 0);
    char file[80] = "\xC7\xC1\xB7\xD0\xC5\xD7\xB6\xF3\\\xBA\xD0\xBC\xF6\xB4\xEB.rsm";
    put(b, file, 80);
    zeros(b, 80);
    for (float f : {0.0f, 0.0f, 40.0f, 0.0f, 0.0f, 0.0f, 2.3f, 2.3f, 2.3f}) put(b, f);
    if (!tree) return b;
    struct Box {
        float lo[3], hi[3];
    };
    std::vector<Box> boxes;
    auto grow = [&](auto&& self, float x0, float z0, float x1, float z1, int level) -> void {
        boxes.push_back(Box{{x0, top, z0}, {x1, 1.0f, z1}});
        if (level == 5) return;
        const float xm = (x0 + x1) * 0.5f, zm = (z0 + z1) * 0.5f;
        self(self, x0, z0, xm, zm, level + 1);
        self(self, xm, z0, x1, zm, level + 1);
        self(self, x0, zm, xm, z1, level + 1);
        self(self, xm, zm, x1, z1, level + 1);
    };
    grow(grow, -780.0f, -980.0f, 780.0f, 980.0f, 0);
    for (const Box& x : boxes) {
        for (int a = 0; a < 3; ++a) put(b, x.hi[a]);
        for (int a = 0; a < 3; ++a) put(b, x.lo[a]);
        for (int a = 0; a < 3; ++a) put(b, (x.hi[a] - x.lo[a]) * 0.5f);
        for (int a = 0; a < 3; ++a) put(b, (x.hi[a] + x.lo[a]) * 0.5f);
    }
    return b;
}

float boxAt(const std::vector<uint8_t>& b, size_t node, int at) {  // 0-2 max, 3-5 min, 6-8 half, 9-11 middle
    float v = 0.0f;
    std::memcpy(&v, b.data() + b.size() - 1365 * 48 + node * 48 + size_t(at) * 4, 4);
    return v;
}

bool near(float a, float b) { return std::fabs(a - b) < 0.01f; }

// the quadtree's leaf (its sixth level) over a place, in prontera()'s order: each box, then its quarters - x and z
// low, x high, z high, both high - over 1560 x 1960 units
size_t leafAt(float x, float z) {
    size_t node = 0, below = 1365;
    float x0 = -780.0f, x1 = 780.0f, z0 = -980.0f, z1 = 980.0f;
    for (int level = 0; level < 5; ++level) {
        below = (below - 1) / 4;
        const float xm = (x0 + x1) * 0.5f, zm = (z0 + z1) * 0.5f;
        const size_t k = (x < xm ? 0 : 1) + (z < zm ? 0 : 2);
        node += 1 + k * below;
        (x < xm ? x1 : x0) = xm;
        (z < zm ? z1 : z0) = zm;
    }
    return node;
}

bool endsWith(const std::string& s, const char* tail) {
    const size_t n = std::strlen(tail);
    return s.size() >= n && s.compare(s.size() - n, n, tail) == 0;
}

}  // namespace

TEST(holiday_tree_for_prontera_alone) {
    CHECK(holiday::treeMap("data\\prontera.rsw"));
    CHECK(holiday::treeMap("DATA\\Prontera.RSW"));
    CHECK(holiday::treeMap("data/prontera.rsw"));
    CHECK(holiday::treeMap("prontera.rsw"));
    CHECK(!holiday::treeMap("data\\prontera.gat"));
    CHECK(!holiday::treeMap("data\\prt_fild08.rsw"));
    CHECK(!holiday::treeMap("data\\xmas_prontera.rsw"));
    CHECK(!holiday::treeMap(nullptr));
}

TEST(holiday_tree_added_to_the_map_file) {
    const std::vector<uint8_t> in = prontera();
    const std::vector<uint8_t> out = holiday::withTree(in.data(), in.size());
    CHECK(out.size() == in.size() + size_t(holiday::kTreeModels) * 252 + size_t(holiday::kTreeTwinkles) * 120);
    rsw::World w;
    std::string error;
    CHECK(rsw::parse(out.data(), out.size(), w, error));
    CHECK(w.models.size() == size_t(1 + holiday::kTreeModels));
    CHECK(w.effects.size() == size_t(holiday::kTreeTwinkles));
    CHECK(w.models.size() > 1 && endsWith(w.models[0].file, "\xBA\xD0\xBC\xF6\xB4\xEB.rsm"));  // the fountain kept
    int trunks = 0;
    for (const rsw::Model& m : w.models) {
        if (!endsWith(m.file, "xmas_\xB4\xAB\xB5\xA4\xC8\xF9\xC6\xAE\xB8\xAE" "1.rsm")) continue;  // the lowest tier
        ++trunks;
        CHECK(near(m.pos[0], -33.0f) && near(m.pos[1], -3.0f) && near(m.pos[2], 73.0f));
        CHECK(near(m.scale[0], 0.4f) && near(m.scale[1], 0.4f) && near(m.scale[2], 0.4f));
        CHECK(near(m.rot[1], 270.0f));
    }
    CHECK(trunks == 1);
    for (size_t i = 1; i < w.models.size(); ++i) {  // all of it in the flowerbed (20 across), above the ground
        const rsw::Model& m = w.models[i];
        CHECK(std::hypot(m.pos[0] + 33.0f, m.pos[2] - 73.0f) < 13.0f);
        CHECK(m.pos[1] < 1.0f && m.pos[1] > -60.0f);
    }
    for (const rsw::Effect& e : w.effects) {
        CHECK(e.id == 165);  // Lutie's twinkles (banjjakii) round the tree
        CHECK(std::hypot(e.pos[0] + 33.0f, e.pos[2] - 73.0f) < 16.0f && e.pos[1] < -5.0f);
    }
    // the quadtree: the boxes over the tree raised to its top (up along -y), the rest as they were
    CHECK(boxAt(out, 0, 4) <= -50.0f);                              // the root's
    CHECK(near(boxAt(out, 0, 7), (boxAt(out, 0, 1) - boxAt(out, 0, 4)) * 0.5f));
    CHECK(near(boxAt(out, 0, 10), (boxAt(out, 0, 1) + boxAt(out, 0, 4)) * 0.5f));
    CHECK(near(boxAt(out, 1, 4), -40.0f));                          // the first quarter (x < 0, z < 0)
    CHECK(boxAt(out, 1 + 341 * 2, 4) <= -50.0f);                     // the third (x < 0, z > 0)
    CHECK(near(boxAt(out, 1 + 341 * 3, 4), -40.0f));                 // the fourth (x > 0, z > 0)
}

TEST(holiday_tree_leaves_other_files_as_they_are) {
    const std::vector<uint8_t> newer = prontera(2, 2);
    CHECK(holiday::withTree(newer.data(), newer.size()).empty());  // a layout of another version: not touched
    const std::vector<uint8_t> whole = prontera();
    CHECK(holiday::withTree(whole.data(), 100).empty());  // cut short
    const std::vector<uint8_t> noTree = prontera(2, 1, false);
    const std::vector<uint8_t> out = holiday::withTree(noTree.data(), noTree.size());  // no quadtree: models alone
    rsw::World w;
    std::string error;
    CHECK(rsw::parse(out.data(), out.size(), w, error) && w.models.size() == size_t(1 + holiday::kTreeModels));
    const uint8_t junk[8] = {'G', 'R', 'S', 'X', 2, 1, 0, 0};
    CHECK(holiday::withTree(junk, sizeof junk).empty());
    CHECK(holiday::withTree(nullptr, 0).empty());
}

// 3.0.25-beta.21 (RO Classic+ - the owner 10.12 «1, 3,4,5,6,7,8,9», its 9: snowmen and presents round Lutie's tree;
// «нужно сделать так чтобы эту функцию можно было включать и выключать»): Lutie's snowmen, gifts and Santa porings on
// Prontera's three other flowerbeds by the fountain ([effects] holiday_snowmen) - a box of their own, the tree's apart
TEST(holiday_snowmen_on_the_three_other_flowerbeds) {
    const std::vector<uint8_t> in = prontera(2, 1, true, -1.0f);  // flat: every box one unit high
    holiday::Decor decor;
    decor.tree = false;
    decor.snowmen = true;
    const std::vector<uint8_t> out = holiday::withTree(in.data(), in.size(), decor);
    CHECK(out.size() == in.size() + size_t(holiday::kSnowmenModels) * 252);
    rsw::World w;
    std::string error;
    CHECK(rsw::parse(out.data(), out.size(), w, error));
    CHECK(w.models.size() == size_t(1 + holiday::kSnowmenModels));
    CHECK(w.effects.empty());
    const float beds[3][2] = {{33.0f, 73.0f}, {-33.0f, 7.0f}, {33.0f, 7.0f}};  // north-east, south-west, south-east
    int onBed[3] = {0, 0, 0}, snowmen = 0, porings = 0, gifts = 0;
    for (size_t i = 1; i < w.models.size(); ++i) {
        const rsw::Model& m = w.models[i];
        CHECK(std::hypot(m.pos[0] + 33.0f, m.pos[2] - 73.0f) > 20.0f);  // the tree's flowerbed left to it
        int bed = -1;
        for (int b = 0; b < 3; ++b)
            if (std::hypot(m.pos[0] - beds[b][0], m.pos[2] - beds[b][1]) < 20.0f) bed = b;
        CHECK(bed >= 0);
        if (bed >= 0) ++onBed[bed];
        CHECK(m.pos[1] < -1.0f && m.pos[1] > -3.0f);  // on the flowers (1.8-2.4 up), under the stone rim's top
        CHECK(m.scale[0] > 0.5f && m.scale[0] < 3.0f && near(m.scale[0], m.scale[1]) && near(m.scale[0], m.scale[2]));
        if (m.file.find("\xB4\xAB\xBB\xE7\xB6\xF7") != std::string::npos) {  // 눈사람: the face to the camera (south)
            ++snowmen;
            const float turn = std::fmod(m.rot[1] + 360.0f, 360.0f);
            CHECK(turn < 30.0f || turn > 330.0f);
        }
        if (m.file.find("\xBB\xEA\xC5\xB8\xC6\xF7\xB8\xB5") != std::string::npos) ++porings;  // 산타포링
        if (m.file.find("\xB9\xDA\xBD\xBA") != std::string::npos) ++gifts;                      // 박스
        CHECK(endsWith(m.file, ".rsm") && m.file.find("xmas_") != std::string::npos);
    }
    CHECK(snowmen == 3 && porings == 2 && gifts == 7);
    CHECK(onBed[0] == 4 && onBed[1] == 4 && onBed[2] == 4);
    // the quadtree: the boxes over the three flowerbeds up to the snowmen's tops (up along -y), the tree's as they
    // were
    for (const auto& b : beds) {
        const size_t leaf = leafAt(b[0], b[1]);
        CHECK(boxAt(out, leaf, 4) <= -20.0f);
        CHECK(near(boxAt(out, leaf, 7), (boxAt(out, leaf, 1) - boxAt(out, leaf, 4)) * 0.5f));
        CHECK(near(boxAt(out, leaf, 10), (boxAt(out, leaf, 1) + boxAt(out, leaf, 4)) * 0.5f));
    }
    CHECK(near(boxAt(out, leafAt(-33.0f, 73.0f), 4), -1.0f));
    CHECK(near(boxAt(out, leafAt(500.0f, 800.0f), 4), -1.0f));
    CHECK(boxAt(out, 0, 4) <= -20.0f);
}

TEST(holiday_tree_and_snowmen_together_or_neither) {
    const std::vector<uint8_t> in = prontera(2, 1, true, -1.0f);
    holiday::Decor both;
    both.snowmen = true;
    const std::vector<uint8_t> out = holiday::withTree(in.data(), in.size(), both);
    rsw::World w;
    std::string error;
    CHECK(rsw::parse(out.data(), out.size(), w, error));
    CHECK(w.models.size() == size_t(1 + holiday::kTreeModels + holiday::kSnowmenModels));
    CHECK(w.effects.size() == size_t(holiday::kTreeTwinkles));
    CHECK(boxAt(out, leafAt(-33.0f, 73.0f), 4) <= -50.0f);  // the tree's
    CHECK(boxAt(out, leafAt(33.0f, 7.0f), 4) <= -20.0f);    // a snowman's
    holiday::Decor none;
    none.tree = false;
    CHECK(holiday::withTree(in.data(), in.size(), none).empty());  // nothing asked: the map as it is
    const std::vector<uint8_t> tree = holiday::withTree(in.data(), in.size());  // as before: the tree alone
    CHECK(rsw::parse(tree.data(), tree.size(), w, error) && w.models.size() == size_t(1 + holiday::kTreeModels));
    CHECK(near(boxAt(tree, leafAt(33.0f, 7.0f), 4), -1.0f));
}

// RO Classic+ 9, its second part ([effects] holiday_music): Prontera's tune (bgm\08.mp3 - Prontera, its houses, as the
// game's mp3nametable.txt says) opened as Lutie's (bgm\59.mp3) - the name as the game gives it (the table's doubled
// slash, any case, a folder before it kept); any other tune as it is
TEST(holiday_music_prontera_tune_as_lutie) {
    CHECK_EQ(holiday::lutieTune("bgm\\08.mp3"), std::string("bgm\\59.mp3"));
    CHECK_EQ(holiday::lutieTune("bgm\\\\08.mp3"), std::string("bgm\\\\59.mp3"));
    CHECK_EQ(holiday::lutieTune("BGM\\08.MP3"), std::string("BGM\\59.mp3"));
    CHECK_EQ(holiday::lutieTune("C:\\Games\\uaRO\\BGM/08.mp3"), std::string("C:\\Games\\uaRO\\BGM/59.mp3"));
    CHECK_EQ(holiday::lutieTune("bgm\\108.mp3"), std::string());
    CHECK_EQ(holiday::lutieTune("bgm\\09.mp3"), std::string());
    CHECK_EQ(holiday::lutieTune("bgm\\59.mp3"), std::string());
    CHECK_EQ(holiday::lutieTune("xbgm\\08.mp3"), std::string());
    CHECK_EQ(holiday::lutieTune("bgm\\08.mp3x"), std::string());
    CHECK_EQ(holiday::lutieTune("08.mp3"), std::string());
    CHECK_EQ(holiday::lutieTune(""), std::string());
    CHECK_EQ(holiday::lutieTune(nullptr), std::string());
}

TEST(holiday_tree_kept_green_under_the_snow) {
    // 3.0.25-beta.41 (the owner 11.12 «да, ёлку оставь зелёной»): Lutie's tree - its own in xmas, the copy on
    // Prontera's square while the holiday shows it - a cone round its trunk the winter's snow leaves alone: its tiers
    // and garland as their models stand (xmas_눈덮힌트리1-3, 트리줄), not the ground, the gifts at its foot nor beside it
    const holiday::Tree lutie = holiday::treeOn("xmas", false);
    CHECK(lutie.size == 1.0f);
    CHECK(std::fabs(lutie.x + 11.97f) < 0.01f && std::fabs(lutie.y + 16.0f) < 0.01f);
    CHECK(std::fabs(lutie.z + 178.36f) < 0.01f);
    // h units over the foot (up is -y), r from the trunk - in Lutie's units
    const auto at = [](const holiday::Tree& t, float h, float r) {
        return holiday::crownAt(t, t.x + r * t.size, t.y - h * t.size, t.z);
    };
    CHECK(at(lutie, 16.0f, 50.0f) > 0.99f);  // the lowest tier's tips: 51.8 at 14-18 up
    CHECK(at(lutie, 30.0f, 42.0f) > 0.99f);  // 42.4 at 27-32
    CHECK(at(lutie, 48.0f, 38.0f) > 0.99f);  // the middle tier's 36.6 at 45-48, the garland's 38.5 at 44-50
    CHECK(at(lutie, 68.0f, 30.5f) > 0.99f);  // the garland's 30.8 at 64-70
    CHECK(at(lutie, 76.0f, 20.5f) > 0.99f);  // the top tier's 20.7 at 74-78
    CHECK(at(lutie, 115.0f, 8.0f) > 0.99f);  // its tip, some 120 up
    CHECK(at(lutie, 0.0f, 20.0f) == 0.0f);   // the ground at its foot
    CHECK(at(lutie, 4.0f, 25.0f) == 0.0f);   // a gift's top
    CHECK(at(lutie, 20.0f, 64.0f) == 0.0f);  // beside it
    CHECK(at(lutie, 130.0f, 0.0f) == 0.0f);  // over its tip
    const holiday::Tree prt = holiday::treeOn("prontera", true);
    CHECK(prt.size == 0.4f && prt.x == -33.0f && prt.y == -3.0f && prt.z == 73.0f);
    CHECK(at(prt, 16.0f, 50.0f) > 0.99f);
    CHECK(at(prt, 0.0f, 20.0f) == 0.0f);
    CHECK(holiday::treeOn("prontera", false).size == 0.0f);  // the holiday not showing it there
    CHECK(holiday::treeOn("prt_fild08", true).size == 0.0f);
    CHECK(holiday::treeOn("xmas_fild01", true).size == 0.0f);
    CHECK(holiday::crownAt(holiday::Tree{}, 0.0f, 0.0f, 0.0f) == 0.0f);
}

TEST(holiday_tree_in_the_games_world_by_the_maps_axes) {
    // 3.0.25-beta.41: the renderers' constants - the trunk's foot along the ground turned by the maps' axes (the file's
    // x and z each the world's or its opposite), its height and size as they are; none without the axes or a tree
    float out[4] = {9.0f, 9.0f, 9.0f, 9.0f};
    const holiday::Tree lutie = holiday::treeOn("xmas", false);
    CHECK(holiday::treeInWorld(lutie, map::Axes{-1, 1, 1}, out));
    CHECK(std::fabs(out[0] - 11.97f) < 0.01f && std::fabs(out[1] + 178.36f) < 0.01f);
    CHECK(out[2] == -16.0f && out[3] == 1.0f);
    CHECK(holiday::treeInWorld(lutie, map::Axes{1, 1, -1}, out));
    CHECK(std::fabs(out[0] + 11.97f) < 0.01f && std::fabs(out[1] - 178.36f) < 0.01f);
    CHECK(!holiday::treeInWorld(lutie, map::Axes{}, out));                     // the axes not found yet
    CHECK(!holiday::treeInWorld(holiday::Tree{}, map::Axes{1, 1, 1}, out));  // no tree on the map
}
