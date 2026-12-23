#include <cmath>
#include <vector>

#include "core/garlands.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.25-beta.6 (the owner 9.12 «делай все, все нравится» - the seasons page's 21): the holiday's garlands along the
// towns' roofs - their bulbs found from the game's own model draws taken back into the world (y down)

namespace {

void quad(std::vector<float>& t, const float a[3], const float b[3], const float c[3], const float d[3]) {
    for (const float* p : {a, b, c, a, c, d})
        for (int k = 0; k < 3; ++k) t.push_back(p[k]);
}

// a gable roof 20 long along x: its ridge at y -30 over z 0, its eaves at y -22 on z -8 and z 8 (over the ground at 0)
std::vector<float> gable() {
    std::vector<float> t;
    const float r0[3] = {0, -30, 0}, r1[3] = {20, -30, 0};
    const float s0[3] = {0, -22, -8}, s1[3] = {20, -22, -8}, n0[3] = {0, -22, 8}, n1[3] = {20, -22, 8};
    quad(t, r0, r1, s1, s0);
    quad(t, r0, r1, n1, n0);
    return t;
}

constexpr size_t kNoLimit = 100000;

bool flat(float, float, float& y) {
    y = 0.0f;
    return true;
}

}  // namespace

TEST(garlands_along_a_roofs_eaves) {
    garlands::Finder f;
    f.noteDraw(gable(), flat);
    CHECK(f.bulbs().size() == 10);  // each eave 20 long: a bulb every 5 units, both ends
    int south = 0, north = 0;
    for (const garlands::Bulb& b : f.bulbs()) {
        CHECK(std::fabs(b.y - (-22.0f + garlands::kHang)) < 0.01f);  // hanging a little under the edge
        CHECK(std::fabs(std::fmod(b.x, garlands::kSpacing)) < 0.01f);
        CHECK(b.x > -0.01f && b.x < 20.01f);
        south += std::fabs(b.z + 8.0f) < 0.01f;
        north += std::fabs(b.z - 8.0f) < 0.01f;
        CHECK(b.colour >= 0 && b.colour < garlands::kColours && b.phase >= 0.0f && b.phase < 1.0f);
    }
    CHECK(south == 5 && north == 5);
    f.noteDraw(gable(), flat);  // seen again next frame: the same bulbs
    CHECK(f.bulbs().size() == 10);
    f.reset();
    CHECK(f.bulbs().empty());
}

TEST(garlands_on_the_lowest_edge_alone) {
    // one slope in two strips: the edge between them is inside the roof - no bulbs there
    std::vector<float> t;
    const float a0[3] = {0, -30, 0}, a1[3] = {20, -30, 0}, b0[3] = {0, -26, -4}, b1[3] = {20, -26, -4};
    const float c0[3] = {0, -22, -8}, c1[3] = {20, -22, -8};
    quad(t, a0, a1, b1, b0);
    quad(t, b0, b1, c1, c0);
    garlands::Finder f;
    f.noteDraw(t, flat);
    CHECK(f.bulbs().size() == 5);
    for (const garlands::Bulb& b : f.bulbs()) CHECK(std::fabs(b.z + 8.0f) < 0.01f);
}

TEST(garlands_not_on_walls_flat_tops_or_low_slopes) {
    std::vector<float> t;
    const float w0[3] = {0, 0, 0}, w1[3] = {20, 0, 0}, w2[3] = {20, -20, 0}, w3[3] = {0, -20, 0};  // a wall
    quad(t, w0, w1, w2, w3);
    const float f0[3] = {0, -20, 0}, f1[3] = {20, -20, 0}, f2[3] = {20, -20, 10}, f3[3] = {0, -20, 10};  // flat
    quad(t, f0, f1, f2, f3);
    garlands::Finder f;
    f.noteDraw(t, flat);
    CHECK(f.bulbs().empty());
    // a slope near the ground (a ramp, a step): none
    std::vector<float> low;
    const float l0[3] = {0, -6, 0}, l1[3] = {20, -6, 0}, l2[3] = {20, -2, -4}, l3[3] = {0, -2, -4};
    quad(low, l0, l1, l2, l3);
    f.noteDraw(low, flat);
    CHECK(f.bulbs().empty());
    // the ground not known there: none
    f.noteDraw(gable(), [](float, float, float&) { return false; });
    CHECK(f.bulbs().empty());
}

TEST(garlands_on_a_two_sided_roof) {
    // a roof whose faces its makers doubled (the back turned out): its eaves still eaves
    std::vector<float> t = gable();
    const size_t n = t.size();
    for (size_t i = 0; i < n; i += 9) {
        const float* a = &t[i];
        const float back[9] = {a[0], a[1], a[2], a[6], a[7], a[8], a[3], a[4], a[5]};
        t.insert(t.end(), back, back + 9);
    }
    garlands::Finder f;
    f.noteDraw(t, flat);
    CHECK(f.bulbs().size() == 10);
}

TEST(garlands_not_on_a_short_edge) {
    // a chimney's or a dormer's little roof: its eaves shorter than kLeastEave - none
    std::vector<float> t;
    const float r0[3] = {0, -30, 0}, r1[3] = {6, -30, 0}, s0[3] = {0, -27, -3}, s1[3] = {6, -27, -3};
    quad(t, r0, r1, s1, s0);
    garlands::Finder f;
    f.noteDraw(t, flat);
    CHECK(f.bulbs().empty());
    CHECK(garlands::kLeastEave > 6.0f && garlands::kLeastEave <= 10.0f);
}

TEST(garlands_plants_by_their_files) {
    // the trees' and flowers' models (their leaves' lower edges look like eaves): none on them
    CHECK(garlands::plantModel("\xB3\xAA\xB9\xAB\xC0\xE2\xC3\xCA\xB2\xC9\\\xB3\xAA\xB9\xAB""01.rsm"));
    CHECK(garlands::plantModel("\xC0\xCF\xBA\xBB\\\xC7\xCF\xBE\xE1\xB9\xFE\xB2\xC9.rsm"));  // 일본\하얀벗꽃
    CHECK(garlands::plantModel("XMAS_\xB4\xAB\xB4\xFD\xC8\xF9\xC6\xAE\xB8\xAE""1.rsm"));  // xmas_눈덮힌트리1
    CHECK(!garlands::plantModel("\xC7\xC1\xB7\xD0\xC5\xD7\xB6\xF3\\\xB9\xCE\xB0\xA1""01.rsm"));  // 민가01
    CHECK(!garlands::plantModel("house\\roof.rsm"));
    // a word's bytes across two letters (the second byte of one, the first of the next): not the word
    CHECK(!garlands::plantModel("\xB0\xB2\xC9\xB0.rsm"));
}

// 3.0.27-beta.56 (core/ring_stands): the plants themselves - a bridge, a plank, a box, a trunk of wood named by the
// same letters (나무) not
TEST(garlands_leaves_by_their_files) {
    const char* const leaves[] = {
        // 나무잡초꽃\나뭇잎01
        "\xB3\xAA\xB9\xAB\xC0\xE2\xC3\xCA\xB2\xC9\\\xB3\xAA\xB9\xB5\xC0\xD9" "01.rsm",
        // 아인브로크\필드나무01
        "\xBE\xC6\xC0\xCE\xBA\xEA\xB7\xCE\xC5\xA9\\\xC7\xCA\xB5\xE5\xB3\xAA\xB9\xAB" "01.rsm",
        // 대만\대만_나무2
        "\xB4\xEB\xB8\xB8\\\xB4\xEB\xB8\xB8_\xB3\xAA\xB9\xAB" "2.rsm",
        // 유노\유노_덤블1
        "\xC0\xAF\xB3\xEB\\\xC0\xAF\xB3\xEB_\xB4\xFD\xBA\xED" "1.rsm",
        // 라헬\덩쿨02
        "\xB6\xF3\xC7\xEF\\\xB5\xA2\xC4\xF0" "02.rsm",
        // 움발라\움발라-나뭇잎3
        "\xBF\xF2\xB9\xDF\xB6\xF3\\\xBF\xF2\xB9\xDF\xB6\xF3-\xB3\xAA\xB9\xB5\xC0\xD9" "3.rsm",
    };
    const char* const wooden[] = {
        // 움발라\움발라-나무다리2
        "\xBF\xF2\xB9\xDF\xB6\xF3\\\xBF\xF2\xB9\xDF\xB6\xF3-\xB3\xAA\xB9\xAB\xB4\xD9\xB8\xAE" "2.rsm",
        // 해변마을\해변가_나무판1
        "\xC7\xD8\xBA\xAF\xB8\xB6\xC0\xBB\\\xC7\xD8\xBA\xAF\xB0\xA1_\xB3\xAA\xB9\xAB\xC6\xC7" "1.rsm",
        // 내부소품\나무상자02
        "\xB3\xBB\xBA\xCE\xBC\xD2\xC7\xB0\\\xB3\xAA\xB9\xAB\xBB\xF3\xC0\xDA" "02.rsm",
        // 외부소품\나무다리
        "\xBF\xDC\xBA\xCE\xBC\xD2\xC7\xB0\\\xB3\xAA\xB9\xAB\xB4\xD9\xB8\xAE" ".rsm",
        // 외부소품\광산_레일01
        "\xBF\xDC\xBA\xCE\xBC\xD2\xC7\xB0\\\xB1\xA4\xBB\xEA_\xB7\xB9\xC0\xCF" "01.rsm",
        // 움발라\움발라-큰나무기둥1-1
        "\xBF\xF2\xB9\xDF\xB6\xF3\\\xBF\xF2\xB9\xDF\xB6\xF3-\xC5\xAB\xB3\xAA\xB9\xAB\xB1\xE2\xB5\xD5" "1-1.rsm",
    };
    for (const char* file : leaves) CHECK(garlands::leafModel(file));
    for (const char* file : wooden) CHECK(!garlands::leafModel(file));
}

TEST(garlands_along_the_roofs_outline_alone) {
    // a house's roof with a raised part in its middle (a tower's, a dormer's): the raised part's eaves inside the
    // roof's outline seen from above - none there; the outer eaves' alone
    std::vector<float> t = gable();
    const float a0[3] = {6, -40, 0}, a1[3] = {14, -40, 0};
    const float b0[3] = {6, -34, -4}, b1[3] = {14, -34, -4}, c0[3] = {6, -34, 4}, c1[3] = {14, -34, 4};
    quad(t, a0, a1, b1, b0);
    quad(t, a0, a1, c1, c0);
    garlands::Finder f;
    f.noteDraw(t, flat);
    CHECK(f.bulbs().size() == 10);
    for (const garlands::Bulb& b : f.bulbs()) CHECK(std::fabs(std::fabs(b.z) - 8.0f) < 0.01f);
}

TEST(garlands_a_bounded_number) {
    garlands::Finder f;
    for (int k = 0; k < 700; ++k) {  // a long street of roofs
        std::vector<float> t = gable();
        for (size_t i = 0; i < t.size(); i += 3) t[i] += float(k) * 30.0f;
        f.noteDraw(t, flat);
    }
    CHECK(f.bulbs().size() == garlands::kMostBulbs);
}

// 3.0.25-beta.13 (the owner 9.12 «сосульки по карнизам — поиск карнизов уже есть от гирлянд ... по идее надо»;
// [effects] season_icicles): icicles along the same eaves - rooted on the edge, a share of the steps along it, most
// short and a few long, the same however often and from whichever face the eave is seen
TEST(garlands_icicles_along_the_same_eaves) {
    garlands::Finder f;
    f.noteDraw(gable(), flat);
    const std::vector<garlands::Icicle> once = f.icicles();
    // each eave 20 long: about 19 steps of kIcicleStep, kIcicleShare kept - some 20 in all on the two
    CHECK(once.size() >= 12 && once.size() <= 30);
    int south = 0, north = 0, longer = 0;
    for (const garlands::Icicle& i : once) {
        CHECK(std::fabs(i.y - -22.0f) < 0.01f);  // rooted on the edge
        CHECK(i.x > -0.01f && i.x < 20.01f);
        CHECK(i.length >= garlands::kIcicleShortest - 1e-4f && i.length <= garlands::kIcicleLongest + 1e-4f);
        CHECK(i.width > 0.0f && i.width <= garlands::kIcicleWidest + 1e-4f && i.width < i.length);
        CHECK(i.phase >= 0.0f && i.phase < 1.0f);
        south += std::fabs(i.z + 8.0f) < 0.01f;
        north += std::fabs(i.z - 8.0f) < 0.01f;
        longer += i.length > 2.0f;
    }
    CHECK(south > 4 && north > 4 && south + north == int(once.size()));
    CHECK(longer >= 1 && longer * 2 < int(once.size()));  // most of them short
    f.noteDraw(gable(), flat);  // the next frame: the same icicles
    CHECK(f.icicles().size() == once.size());
    garlands::Finder back;  // its faces the other way round: the same icicles
    std::vector<float> t = gable(), turned;
    for (size_t k = t.size(); k >= 9; k -= 9) turned.insert(turned.end(), t.begin() + long(k) - 9, t.begin() + long(k));
    back.noteDraw(turned, flat);
    CHECK(back.icicles().size() == once.size());
    f.reset();
    CHECK(f.icicles().empty());
}

TEST(garlands_icicles_go_on_when_the_bulbs_are_full) {
    // the bulbs' bound reached - the icicles still found (each its own bound), and the other way round
    garlands::Finder noBulbs(0);
    noBulbs.noteDraw(gable(), flat);
    CHECK(noBulbs.bulbs().empty() && noBulbs.icicles().size() >= 12);
    garlands::Finder few(kNoLimit, 3);
    few.noteDraw(gable(), flat);
    CHECK(few.icicles().size() == 3 && few.bulbs().size() == 10);
}
