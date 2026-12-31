// 3.0.11-beta.153 (task 3 of the remaining windows, the login's part three): the game's character make in the new look
// (core/char_make) - the stats in the game's three pairs (STR - INT, AGI - LUK, VIT - DEX, each pair 10 together) and
// the game's buttons moving a point inside a pair, the hair's style and colour, the hexagon
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "core/char_make.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

charmake::Texts texts() {
    charmake::Texts t;
    t.title = "Новий персонаж";
    t.name = "Ім'я";
    t.nameHint = "4–23 літери";
    t.hair = "Зачіска";
    t.colour = "Колір";
    t.pairsHint = "Очки переходять у парі: разом завжди 10";
    t.make = "Створити";
    t.cancel = "Скасувати";
    const char* const stats[6] = {"STR", "AGI", "VIT", "INT", "DEX", "LUK"};
    for (int i = 0; i < 6; ++i) t.stats[i] = stats[i];
    return t;
}

}  // namespace

// The game's pairs (FUN_0045c5f0): a point to STR 0x8b (INT gives it), to INT 0x8e, to AGI 0x8c (from LUK), to LUK
// 0x90, to VIT 0x8d (from DEX), to DEX 0x8f; the giving stat keeps 1 at least
TEST(char_make_pairs_and_the_games_buttons) {
    CHECK(charmake::kPairs[0].left == 0 && charmake::kPairs[0].right == 3);  // STR - INT
    CHECK(charmake::kPairs[1].left == 1 && charmake::kPairs[1].right == 5);  // AGI - LUK
    CHECK(charmake::kPairs[2].left == 2 && charmake::kPairs[2].right == 4);  // VIT - DEX
    CHECK(charmake::pointButton(0, true) == 0x8b && charmake::pointButton(0, false) == 0x8e);
    CHECK(charmake::pointButton(1, true) == 0x8c && charmake::pointButton(1, false) == 0x90);
    CHECK(charmake::pointButton(2, true) == 0x8d && charmake::pointButton(2, false) == 0x8f);
    charmake::Fields f;
    f.stats[0] = 9;  // STR 9, INT 1
    f.stats[3] = 1;
    CHECK(!charmake::canMove(f, 0, true) && charmake::canMove(f, 0, false));
    CHECK(charmake::canMove(f, 1, true) && charmake::canMove(f, 1, false));
}

// The hair: its style 1-23 (0xa0 on, 0xa1 back - round), its colour 0-8 (0xd5 on - round, so back is 8 times on)
TEST(char_make_hair_buttons) {
    CHECK(charmake::hairButton(true) == 0xa0 && charmake::hairButton(false) == 0xa1);
    CHECK(charmake::kColourButton == 0xd5);
    CHECK(charmake::colourPresses(true) == 1 && charmake::colourPresses(false) == 8);
    CHECK(charmake::kMakeButton == 0x76 && charmake::kCancelButton == 0x77);
}

// 3.0.18-beta.228 (the keyboard concept, stage 5: the character make by the keys): ↑ ↓ go round the rows - the name
// (-1: its field's caret takes ← →), the hair, its colour, the three pairs; ← → change the row chosen
TEST(char_make_rows_by_keys) {
    using charmake::keyRow;
    CHECK_EQ(keyRow(-1, true), 0);  // from the name down: the hair
    CHECK_EQ(keyRow(0, true), 1);
    CHECK_EQ(keyRow(charmake::kRows - 1, true), -1);  // past the last pair: the name again
    CHECK_EQ(keyRow(-1, false), charmake::kRows - 1);  // up from the name: the last pair
    CHECK_EQ(keyRow(0, false), -1);                    // up from the hair: the name
    CHECK_EQ(keyRow(3, false), 2);
    CHECK_EQ(keyRow(9, true), 0);  // out of the rows: as from the name
    CHECK(!charmake::keySides(-1));  // the name: ← → move its caret
    CHECK(charmake::keySides(0) && charmake::keySides(charmake::kRows - 1));
    CHECK(!charmake::keySides(charmake::kRows));
}

// 3.0.22-beta.46 (R-VE23RV «выбор статов похожим на тот как было в старом клиенте»; the owner picked variant A of
// uaro.kiev.ua/docs/char-stats: «6 угольник и остальных не надо»): the six stats on a hexagon's corners, each pair
// facing - INT over STR, AGI over LUK, DEX over VIT; a corner's press takes a point from the one facing it
TEST(char_make_hexagon_corners_face_their_pairs) {
    for (int k = 0; k < 6; ++k) {
        const int a = charmake::kHexOrder[k], b = charmake::kHexOrder[(k + 3) % 6];
        bool paired = false;
        for (const charmake::Pair& p : charmake::kPairs)
            paired = paired || (p.left == a && p.right == b) || (p.left == b && p.right == a);
        CHECK(paired);
    }
    CHECK_EQ(charmake::kHexOrder[0], 3);  // INT at the top, STR under it, as the old client
    CHECK_EQ(charmake::kHexOrder[3], 0);
    const charmake::Move str = charmake::cornerMove(0), intel = charmake::cornerMove(3);
    CHECK(str.pair == 0 && str.toLeft);
    CHECK(intel.pair == 0 && !intel.toLeft);
    CHECK(charmake::cornerMove(4).pair == 2 && !charmake::cornerMove(4).toLeft);  // DEX: VIT - DEX's right
}

TEST(char_make_hexagon_picture_follows_the_stats) {
    charmake::Fields f;
    const panel::Picture even = charmake::hexPicture(f.stats, 200);
    CHECK_EQ(even.width, 200);
    CHECK_EQ(even.height, 200);
    if (even.width != 200) return;
    const auto alpha = [](const panel::Picture& p, int x, int y) {
        return p.px[size_t(y) * size_t(p.width) + size_t(x)] >> 24;
    };
    // up from the middle: inside the shape at a third of the way with 5 points; at 85 % only with INT 9
    const int c = 100, r = charmake::hexRadius(200);
    CHECK(alpha(even, c, c - r / 3) > alpha(even, c + 1, 3));
    f.stats[3] = 9, f.stats[0] = 1;
    const panel::Picture tall = charmake::hexPicture(f.stats, 200);
    const int y = c - r * 85 / 100;
    const auto red = [](const panel::Picture& p, int x, int y) {
        return (p.px[size_t(y) * size_t(p.width) + size_t(x)] >> 16) & 255;
    };
    CHECK(red(tall, c, y) > red(even, c, y) + 40);  // gold there now, the dark ground before
}

// 3.0.29-beta.44: the hexagon as it was drawn until then - each pixel's sixteen points asked of both shapes and its
// distance to each of the 21 lines (20-230 ms a press on a quick processor, 100-240 on the players'); the quick
// drawing must give the same picture
namespace {
struct P2 {
    float x, y;
};
float segmentDistance(P2 p, P2 a, P2 b) {
    const float dx = b.x - a.x, dy = b.y - a.y, l = dx * dx + dy * dy;
    float t = l > 0 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / l : 0;
    t = std::clamp(t, 0.0f, 1.0f);
    const float ex = a.x + t * dx - p.x, ey = a.y + t * dy - p.y;
    return std::sqrt(ex * ex + ey * ey);
}
bool inside(const std::vector<P2>& poly, float x, float y) {  // even-odd
    bool in = false;
    for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
        if ((poly[i].y > y) != (poly[j].y > y) &&
            x < (poly[j].x - poly[i].x) * (y - poly[i].y) / (poly[j].y - poly[i].y) + poly[i].x)
            in = !in;
    return in;
}
// `top` (straight ARGB, its alpha scaled by `cover`) over the premultiplied pixel
void over(uint32_t& px, uint32_t argb, float cover) {
    const float a = float(argb >> 24) / 255.0f * std::clamp(cover, 0.0f, 1.0f);
    if (a <= 0) return;
    float c[4] = {float(px >> 24), float((px >> 16) & 255), float((px >> 8) & 255), float(px & 255)};
    const float s[4] = {255.0f, float((argb >> 16) & 255), float((argb >> 8) & 255), float(argb & 255)};
    for (int i = 0; i < 4; ++i) c[i] = s[i] * a + c[i] * (1 - a);
    px = uint32_t(std::lround(c[0])) << 24 | uint32_t(std::lround(c[1])) << 16 | uint32_t(std::lround(c[2])) << 8 |
         uint32_t(std::lround(c[3]));
}
panel::Picture slowHexagon(const int stats[6], int side) {
    panel::Picture p;
    if (side <= 0) return p;
    p.width = p.height = side;
    p.px.assign(size_t(side) * size_t(side), 0);
    const float c = float(side) / 2, r = float(charmake::hexRadius(side)), line = std::max(1.0f, float(side) / 300.0f);
    const auto at = [&](int k, float rr) {
        const float a = -3.14159265f / 2 + float(k) * 3.14159265f / 3;
        return P2{c + rr * std::cos(a), c + rr * std::sin(a)};
    };
    std::vector<P2> outer, shape;
    for (int k = 0; k < 6; ++k) {
        outer.push_back(at(k, r));
        shape.push_back(at(k, r * float(std::clamp(stats[charmake::kHexOrder[k]], 0, 9)) / 9.0f));
    }
    std::vector<std::pair<P2, P2>> grid;
    for (const float f : {1.0f, 2.0f / 3, 1.0f / 3})
        for (int k = 0; k < 6; ++k) grid.push_back({at(k, r * f), at(k + 1, r * f)});
    for (int k = 0; k < 3; ++k) grid.push_back({at(k, r), at(k + 3, r)});
    constexpr int kSub = 4;
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            uint32_t& px = p.px[size_t(y) * size_t(side) + size_t(x)];
            int inOuter = 0, inShape = 0;
            for (int sy = 0; sy < kSub; ++sy)
                for (int sx = 0; sx < kSub; ++sx) {
                    const float fx = float(x) + (float(sx) + 0.5f) / kSub, fy = float(y) + (float(sy) + 0.5f) / kSub;
                    inOuter += inside(outer, fx, fy);
                    inShape += inside(shape, fx, fy);
                }
            const P2 m{float(x) + 0.5f, float(y) + 0.5f};
            over(px, 0xE00C1019, float(inOuter) / (kSub * kSub));
            float g = 1e9f;
            for (const auto& [a, b] : grid) g = std::min(g, segmentDistance(m, a, b));
            over(px, 0xFF2E3650, line - g + 0.5f);
            over(px, 0x8CD8B46A, float(inShape) / (kSub * kSub));
            float e = 1e9f;
            for (size_t i = 0; i < shape.size(); ++i) e = std::min(e, segmentDistance(m, shape[i], shape[(i + 1) % 6]));
            over(px, 0xFFD8B46A, line * 1.5f - e + 0.5f);
            float d = 1e9f;
            for (const P2& q : shape) d = std::min(d, std::hypot(m.x - q.x, m.y - q.y));
            over(px, 0xFFF1D9A0, line * 3.0f - d + 0.5f);
        }
    return p;
}
}  // namespace

TEST(char_make_hexagon_quick_drawing_is_the_same_picture) {
    const int sets[4][6] = {{5, 5, 5, 5, 5, 5}, {1, 9, 1, 9, 1, 9}, {9, 1, 5, 1, 7, 9}, {2, 3, 4, 8, 6, 7}};
    for (const auto& stats : sets)
        for (const int side : {60, 143, 260}) {
            const panel::Picture was = slowHexagon(stats, side), now = charmake::hexPicture(stats, side);
            CHECK_EQ(now.px.size(), was.px.size());
            if (now.px.size() != was.px.size()) return;
            int most = 0;
            double sum = 0;
            for (size_t i = 0; i < was.px.size(); ++i)
                for (int s = 0; s < 32; s += 8) {
                    const int d = std::abs(int(was.px[i] >> s & 255) - int(now.px[i] >> s & 255));
                    most = std::max(most, d);
                    sum += d;
                }
            CHECK(most <= 24);  // an edge's pixel: its share by sixteenths before, by its length now
            CHECK(sum / double(was.px.size() * 4) < 0.15);
        }
    const panel::Picture even = slowHexagon(sets[0], 143), other = charmake::hexPicture(sets[1], 143);
    size_t far = 0;  // other stats: another picture (what is compared above is the shape, not the ground)
    for (size_t i = 0; i < even.px.size(); ++i)
        far += std::abs(int(even.px[i] >> 16 & 255) - int(other.px[i] >> 16 & 255)) > 24;
    CHECK(far > 1000);
}
