#include <algorithm>
#include <cmath>
#include <vector>

#include "core/twin.hpp"
#include "core/twin_grid.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {
const uint32_t kMagenta = 0xFFFF00FF;  // the game's transparent clear
uint32_t at(const TwinPicture& t, int x, int y) { return t.twin()[size_t(y) * size_t(t.twinWidth()) + size_t(x)]; }
}  // namespace

TEST(twin_transparency_is_the_game_upload_rule) {
    CHECK(transparentAtUpload(0xFFFF00FF));
    CHECK(transparentAtUpload(0x00FF00FF));   // GDI writes alpha 0; the game forces 0xFF before the upload
    CHECK(transparentAtUpload(0xFFF807F8));   // magenta in 5 bits
    CHECK(!transparentAtUpload(0xFFF808F8));  // green 0x08 is 1 in 5 bits
    CHECK(!transparentAtUpload(0xFFF0F0F0));
    CHECK_EQ(twinValue(0x00123456), 0xFF123456u);
    CHECK_EQ(twinValue(kMagenta), 0u);
}

TEST(twin_over_is_premultiplied) {
    CHECK_EQ(over(0xFF102030, 0xFF405060), 0xFF102030u);
    CHECK_EQ(over(0, 0xFF405060), 0xFF405060u);
    CHECK_EQ(over(0x80400000, 0xFF0000FF), 0xFF40007Fu);  // half red over blue
    CHECK_EQ(over(0x80400000, 0), 0x80400000u);
}

TEST(twin_picture_enlarges_the_game_pixels) {
    // 3 x 2 at 1.75: columns [0,1) [1,3) [3,5), rows [0,1) [1,3); the magenta pixel is transparent.
    const std::vector<uint32_t> dib = {0xFF0000AA, 0xFF0000BB, kMagenta, 0xFF0000DD, 0xFF0000EE, 0xFF0000FF};
    const TwinPicture t(dib.data(), 3, 2, 1.75);
    CHECK_EQ(t.twinWidth(), 5);
    CHECK_EQ(t.twinHeight(), 3);
    CHECK_EQ(at(t, 0, 0), 0xFF0000AAu);
    CHECK_EQ(at(t, 1, 0), 0xFF0000BBu);
    CHECK_EQ(at(t, 2, 0), 0xFF0000BBu);
    CHECK_EQ(at(t, 3, 0), 0u);
    CHECK_EQ(at(t, 0, 1), 0xFF0000DDu);
    CHECK_EQ(at(t, 0, 2), 0xFF0000DDu);
    CHECK_EQ(at(t, 4, 2), 0xFF0000FFu);
}

TEST(twin_picture_overwrite_erases_what_sync_keeps) {
    const std::vector<uint32_t> dib(16, 0xFF808080);
    TwinPicture t(dib.data(), 4, 4, 2.0);
    t.twin()[size_t(2 * t.twinWidth() + 2)] = 0xFF000000;  // a letter's pixel in game pixel (1, 1)
    CHECK_EQ(t.sync(dib.data(), Rect{0, 0, 4, 4}), 0);      // the game's pixels did not change: sync keeps it
    CHECK_EQ(at(t, 2, 2), 0xFF000000u);
    t.overwrite(dib.data(), Rect{1, 1, 2, 2});              // a Clear of that pixel erases it
    CHECK_EQ(at(t, 2, 2), 0xFF808080u);
    t.overwrite(dib.data(), Rect{-5, -5, 50, 50});          // cut to the picture
    CHECK_EQ(at(t, 7, 7), 0xFF808080u);
}

TEST(twin_picture_sync_takes_changed_colours_only) {
    std::vector<uint32_t> dib(4, 0xFF808080);
    TwinPicture t(dib.data(), 2, 2, 2.0);
    dib[1] = 0xFF00FF00;  // a new colour
    dib[2] = 0x00808080;  // the alpha byte only: the game's own business before an upload
    CHECK_EQ(t.sync(dib.data(), Rect{0, 0, 2, 2}), 1);
    CHECK_EQ(at(t, 2, 0), 0xFF00FF00u);
    CHECK_EQ(at(t, 3, 1), 0xFF00FF00u);
    CHECK_EQ(at(t, 0, 2), 0xFF808080u);
    CHECK_EQ(t.sync(dib.data(), Rect{0, 0, 2, 2}), 0);  // the copy followed
}

TEST(twin_picture_absorb_keeps_the_twin) {
    std::vector<uint32_t> dib(4, 0xFF808080);
    TwinPicture t(dib.data(), 2, 2, 2.0);
    dib[0] = 0x00000000;  // the game's small letter
    t.absorb(dib.data(), Rect{0, 0, 2, 2});
    CHECK_EQ(at(t, 0, 0), 0xFF808080u);  // the twin has its own letters
    CHECK_EQ(t.sync(dib.data(), Rect{0, 0, 2, 2}), 0);
}

TEST(twin_picture_copy_from_lays_the_child_over) {
    // A 3 x 2 child at (1, 1) of an 8 x 4 parent, K = 1.75: its magenta pixel keeps the parent, its red ones cover it,
    // and a half-covered letter edge on its transparent part blends.
    std::vector<uint32_t> parent(32, 0xFF0000FF);
    TwinPicture p(parent.data(), 8, 4, 1.75);
    const std::vector<uint32_t> kid = {kMagenta, 0xFFFF0000, 0xFFFF0000, 0xFFFF0000, 0xFFFF0000, 0xFFFF0000};
    TwinPicture c(kid.data(), 3, 2, 1.75);
    c.twin()[0] = 0x80400000;  // twin pixel (0, 0): the block of the magenta game pixel
    for (int y = 1; y < 3; ++y)  // what the game's copy does to the parent's pixels
        for (int x = 1; x < 4; ++x) {
            const uint32_t v = kid[size_t(y - 1) * 3 + size_t(x - 1)];
            if (v != kMagenta) parent[size_t(y) * 8 + size_t(x)] = v;
        }
    p.copyFrom(parent.data(), c, 1, 1, 3, 2);
    // The child starts at the parent's block of game pixel 1 - twin (1, 1) - and ends before the block of 4, twin 7;
    // the parent's blocks need six columns there, the child has five: its last one repeats.
    CHECK_EQ(at(p, 1, 1), over(0x80400000, 0xFF0000FF));
    CHECK_EQ(at(p, 2, 1), 0xFFFF0000u);
    CHECK_EQ(at(p, 6, 2), 0xFFFF0000u);
    CHECK_EQ(at(p, 7, 1), 0xFF0000FFu);  // game pixel 4: past the copy
    CHECK_EQ(at(p, 0, 1), 0xFF0000FFu);
    CHECK_EQ(p.sync(parent.data(), Rect{0, 0, 8, 4}), 0);  // the copy followed the game
}

TEST(twin_picture_copy_from_a_child_at_another_scale_enlarges) {
    std::vector<uint32_t> parent(16, 0xFF0000FF);
    TwinPicture p(parent.data(), 4, 4, 1.75);
    const std::vector<uint32_t> kid(4, 0xFFFF0000);
    const TwinPicture c(kid.data(), 2, 2, 2.0);  // made before the scale changed
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 2; ++x) parent[size_t(y) * 4 + size_t(x)] = 0xFFFF0000;
    p.copyFrom(parent.data(), c, 0, 0, 2, 2);
    CHECK_EQ(at(p, 0, 0), 0xFFFF0000u);
    CHECK_EQ(at(p, 2, 2), 0xFFFF0000u);  // game pixel (1, 1): [1, 3) x [1, 3)
    CHECK_EQ(at(p, 3, 3), 0xFF0000FFu);
}

TEST(twin_picture_copy_from_region_is_the_game_clipping) {
    Rect r;
    CHECK(!copyFromRegion(-1, 0, 5, 5, 8, 4, r));  // negative: the game compares unsigned and copies nothing
    CHECK(!copyFromRegion(0, -5, 5, 5, 8, 4, r));
    CHECK(!copyFromRegion(8, 0, 5, 5, 8, 4, r));
    CHECK(!copyFromRegion(0, 0, 0, 3, 8, 4, r));
    CHECK(copyFromRegion(5, 2, 10, 10, 8, 4, r));
    CHECK(r == (Rect{5, 2, 8, 4}));
}

TEST(twin_picture_texels_cut_a_rect) {
    std::vector<uint32_t> dib(300 * 2);
    for (size_t i = 0; i < dib.size(); ++i) dib[i] = 0xFF000000u | uint32_t(i % 300);  // a colour per column
    const TwinPicture t(dib.data(), 300, 2, 1.75);
    const TwinSpan second = tileSpan(256, 44, t.twinWidth(), 1.75);  // the second tile: [448, 525)
    std::vector<uint32_t> texels;
    t.texels(Rect{second.first, 0, second.end, t.twinHeight()}, texels);
    CHECK_EQ(texels.size(), size_t(77 * 3));
    CHECK_EQ(texels[0], 0xFF000000u | 256u);  // twin column 448 starts game column 256
    CHECK_EQ(texels[76], 0xFF000000u | 299u);
    CHECK_EQ(texels[77 * 2], 0xFF000000u | 256u);
}

TEST(twin_picture_reports_the_twin_pixels_it_changed) {
    std::vector<uint32_t> dib(16, 0xFF808080);
    TwinPicture t(dib.data(), 4, 4, 1.75);  // a 7 x 7 twin: edges 0 1 3 5 7
    CHECK(t.takeChanged() == (Rect{0, 0, 7, 7}));  // a new twin is all new
    CHECK(t.takeChanged().empty());
    CHECK_EQ(t.sync(dib.data(), Rect{0, 0, 4, 4}), 0);
    CHECK(t.takeChanged().empty());  // nothing changed, nothing to load
    dib[1 * 4 + 2] = 0xFF000000;     // game pixel (2, 1)
    t.sync(dib.data(), Rect{0, 0, 4, 4});
    CHECK(t.takeChanged() == (Rect{3, 1, 5, 3}));
    t.overwrite(dib.data(), Rect{0, 3, 1, 4});  // game pixel (0, 3)
    t.absorb(dib.data(), Rect{0, 0, 4, 4});     // the copy only
    CHECK(t.takeChanged() == (Rect{0, 5, 1, 7}));
    t.touch(Rect{-3, -3, 2, 2});  // cut to the twin
    CHECK(t.takeChanged() == (Rect{0, 0, 2, 2}));
}

TEST(twin_picture_bytes_for_matches_a_made_one) {
    const std::vector<uint32_t> dib(30 * 20, 0xFF000000);
    const TwinPicture t(dib.data(), 30, 20, 2.625);
    CHECK_EQ(TwinPicture::bytesFor(30, 20, 2.625), t.bytes());
}

TEST(twin_picture_copy_pixels_replaces_every_pixel_it_writes) {
    // The game's CopyPixels writes every pixel of its rectangle: a skin repainted over the edge of a crisp letter
    // erases it even where the small picture does not change (review 0.5.0 I1; sync keeps it).
    const std::vector<uint32_t> dib(8, 0xFF808080);  // 4 x 2
    TwinPicture t(dib.data(), 4, 2, 2.0);            // 8 x 4
    t.twin()[2] = 0xFF000000;                        // a letter's edge in game pixel (1, 0)
    const std::vector<uint32_t> skin(2, 0xFF808080);
    CHECK_EQ(t.sync(dib.data(), Rect{1, 0, 3, 1}), 0);  // the small pixels did not change
    t.copyPixels(dib.data(), 1, 0, 2, 1, skin.data(), false);
    CHECK_EQ(at(t, 2, 0), 0xFF808080u);
}

TEST(twin_picture_copy_pixels_key_skips_exact_magenta) {
    std::vector<uint32_t> dib(4, 0xFF808080);  // 2 x 2
    TwinPicture t(dib.data(), 2, 2, 2.0);      // 4 x 4
    t.twin()[0] = 0xFF000000;                  // details in game pixels (0, 0) and (1, 0)
    t.twin()[2] = 0xFF000000;
    const std::vector<uint32_t> src = {kMagenta, 0xFF808080};
    t.copyPixels(dib.data(), 0, 0, 2, 1, src.data(), true);
    CHECK_EQ(at(t, 0, 0), 0xFF000000u);  // skipped: the game kept its pixel, the twin keeps its detail
    CHECK_EQ(at(t, 2, 0), 0xFF808080u);
    dib[0] = kMagenta;  // without the key the game writes the magenta too
    t.copyPixels(dib.data(), 0, 0, 2, 1, src.data(), false);
    CHECK_EQ(at(t, 0, 0), 0u);
}

TEST(twin_picture_copy_pixels_stops_where_the_game_stops) {
    // The game stops at the first row whose first destination pixel is 0x00000000 (black GDI text).
    std::vector<uint32_t> dib(9, 0xFF808080);  // 3 x 3
    dib[2 * 3 + 1] = 0x00000000;               // the start of row 2 at x = 1
    CHECK_EQ(copyPixelsRows(dib.data(), 3, 3, 1, 0, 3), 2);
    CHECK_EQ(copyPixelsRows(dib.data(), 3, 3, 0, 0, 3), 3);
    CHECK_EQ(copyPixelsRows(dib.data(), 3, 3, 1, -5, 3), 3);  // starts outside the picture: the game reads elsewhere
    CHECK_EQ(copyPixelsRows(dib.data(), 3, 3, 1, 2, 1), 0);
    TwinPicture t(dib.data(), 3, 3, 2.0);
    t.twin()[size_t(4 * 6 + 2)] = 0xFF000000;  // a detail in game pixel (1, 2): a row the game does not write
    const std::vector<uint32_t> src(6, 0xFF808080);
    t.copyPixels(dib.data(), 1, 0, 2, copyPixelsRows(dib.data(), 3, 3, 1, 0, 3), src.data(), false);
    CHECK_EQ(at(t, 2, 4), 0xFF000000u);
}

TEST(twin_picture_copy_pixels_wraps_past_the_right_edge) {
    std::vector<uint32_t> dib(6, 0xFF808080);  // 3 x 2
    TwinPicture t(dib.data(), 3, 2, 2.0);      // 6 x 4
    const std::vector<uint32_t> src = {0xFF00FF00, 0xFF0000FF};
    dib[2] = src[0];  // what the game wrote: (2, 0) and, past the right edge, (0, 1)
    dib[3] = src[1];
    t.copyPixels(dib.data(), 2, 0, 2, 1, src.data(), false);
    CHECK_EQ(at(t, 4, 0), 0xFF00FF00u);
    CHECK_EQ(at(t, 0, 2), 0xFF0000FFu);
    CHECK_EQ(at(t, 2, 2), 0xFF808080u);
}

TEST(twin_picture_copy_from_leaves_the_game_holes) {
    // The game copies every child pixel but exactly 0xFFFF00FF; one its upload then makes transparent - magenta in
    // 5 bits, or GDI's magenta with alpha 0 - is a hole in the parent, and so in the twin (0.5.0 review M1).
    std::vector<uint32_t> parent(16, 0xFF0000FF);  // 4 x 4
    TwinPicture p(parent.data(), 4, 4, 2.0);
    const std::vector<uint32_t> kid = {0xFFF807F8, 0x00FF00FF, kMagenta, 0xFFFF0000};  // 2 x 2
    const TwinPicture c(kid.data(), 2, 2, 2.0);
    for (int y = 0; y < 2; ++y)  // what the game's copy does to the parent's pixels
        for (int x = 0; x < 2; ++x) {
            const uint32_t v = kid[size_t(y) * 2 + size_t(x)];
            if (v != kMagenta) parent[size_t(y) * 4 + size_t(x)] = v;
        }
    p.copyFrom(parent.data(), c, 0, 0, 2, 2);
    CHECK_EQ(at(p, 0, 0), 0u);           // 5-bit magenta: a hole
    CHECK_EQ(at(p, 2, 0), 0u);           // GDI's magenta: a hole
    CHECK_EQ(at(p, 0, 2), 0xFF0000FFu);  // exactly 0xFFFF00FF: not copied, the parent stays
    CHECK_EQ(at(p, 2, 2), 0xFFFF0000u);
    CHECK_EQ(p.sync(parent.data(), Rect{0, 0, 4, 4}), 0);
}

TEST(twin_picture_paint_puts_a_larger_icon_over_the_twin) {
    // 0.14, AI icons: a 2x2 game icon at (1,1) of a 4x4 window, twin at K = 2; the AI made it 4 times larger (8x8):
    // its twin pixels take the picture box-filtered, over what the twin had; the rest of the twin stays.
    std::vector<uint32_t> dib(16, 0xFF202020);
    TwinPicture t(dib.data(), 4, 4, 2.0);
    t.takeChanged();
    std::vector<uint32_t> icon(64, 0xFFFF0000);  // red
    for (int y = 4; y < 8; ++y)
        for (int x = 4; x < 8; ++x) icon[size_t(y * 8 + x)] = 0x00000000;  // its bottom right quarter transparent
    t.paint(Rect{1, 1, 3, 3}, icon.data(), 8, 8);
    CHECK_EQ(at(t, 2, 2), 0xFFFF0000u);  // the icon's top left twin pixel: red
    CHECK_EQ(at(t, 5, 5), 0xFF202020u);  // under its transparent quarter: what was there
    CHECK_EQ(at(t, 1, 1), 0xFF202020u);  // outside the icon: untouched
    CHECK_EQ(at(t, 6, 6), 0xFF202020u);
    // A twin pixel half covered by the transparent quarter blends.
    std::vector<uint32_t> half(64, 0xFFFF0000);
    for (int y = 0; y < 8; ++y) half[size_t(y * 8 + 7)] = 0;  // the last column of the picture transparent
    TwinPicture u(dib.data(), 4, 4, 2.0);
    u.paint(Rect{1, 1, 3, 3}, half.data(), 8, 8);
    const uint32_t edge = at(u, 5, 2);  // covers picture columns 6 and 7: half red, half the grey under it
    CHECK_EQ(edge >> 24, 0xFFu);
    CHECK(((edge >> 16) & 255) > 0x80 && ((edge >> 16) & 255) < 0xA0);
    CHECK(t.takeChanged() == (Rect{2, 2, 6, 6}));
    // Outside the picture: nothing.
    t.paint(Rect{3, 3, 5, 5}, icon.data(), 8, 8);
    CHECK(t.takeChanged().empty());
}

TEST(twin_picture_paint_without_the_key_writes_holes_too) {
    // 0.14.2: a picture the game copies without its key writes every pixel, and its magenta ones become holes in the
    // window; its larger one does the same - transparent where it is, not the twin's old pixels.
    std::vector<uint32_t> dib(16, 0xFF202020);
    TwinPicture t(dib.data(), 4, 4, 2.0);
    std::vector<uint32_t> icon(64, 0xFF00FF00);
    for (size_t i : {0, 1, 8, 9}) icon[i] = 0;  // its top left corner transparent: the twin pixel over it
    t.paint(Rect{1, 1, 3, 3}, icon.data(), 8, 8, false);
    CHECK_EQ(at(t, 2, 2), 0u);           // a hole
    CHECK_EQ(at(t, 5, 5), 0xFF00FF00u);  // green
    CHECK_EQ(at(t, 1, 1), 0xFF202020u);  // outside: untouched
    TwinPicture u(dib.data(), 4, 4, 2.0);
    u.paint(Rect{1, 1, 3, 3}, icon.data(), 8, 8, true);
    CHECK_EQ(at(u, 2, 2) >> 24, 0xFFu);  // over: the grey under it shows
}

TEST(twin_picture_changed_pixels_make_a_picture) {
    // 0.15: a sprite the game drew into the window (the equipment window's character): what differs from the copy,
    // as a picture of its box, the rest transparent; the window's magenta transparent too.
    std::vector<uint32_t> dib(64, 0xFF202020);
    TwinPicture t(dib.data(), 8, 8, 2.0);
    Rect box;
    std::vector<uint32_t> argb;
    CHECK(!t.changedPicture(dib.data(), Rect{0, 0, 8, 8}, box, argb));
    dib[size_t(2 * 8 + 3)] = 0xFFFF0000;  // (3, 2)
    dib[size_t(4 * 8 + 5)] = 0xFF00FF00;  // (5, 4)
    dib[size_t(3 * 8 + 4)] = 0xFFFF00FF;  // (4, 3): magenta, a hole
    dib[size_t(6 * 8 + 6)] = 0x00202020;  // only the alpha byte: no change
    CHECK(t.changedPicture(dib.data(), Rect{0, 0, 8, 8}, box, argb));
    CHECK(box == (Rect{3, 2, 6, 5}));
    CHECK_EQ(argb.size(), size_t(9));
    CHECK_EQ(argb[0], 0xFFFF0000u);
    CHECK_EQ(argb[8], 0xFF00FF00u);
    CHECK_EQ(argb[4], 0u);  // the magenta
    CHECK_EQ(argb[1], 0u);  // unchanged
}

TEST(twin_picture_keep_and_put_bring_back_what_was_under) {
    // 0.22.8: an AI icon that comes back after the game's own icon went into the twin goes over what was there before
    // it: keep() takes those twin pixels, put() writes them back.
    std::vector<uint32_t> dib(16, 0xFF202020);
    TwinPicture t(dib.data(), 4, 4, 2.0);
    std::vector<uint32_t> under;
    t.keep(Rect{1, 1, 3, 3}, under);
    CHECK_EQ(under.size(), size_t(16));  // 2 x 2 game pixels, 4 x 4 twin pixels
    const std::vector<uint32_t> icon(4, 0xFFFF0000);
    for (int y = 1; y < 3; ++y)
        for (int x = 1; x < 3; ++x) dib[size_t(y * 4 + x)] = 0xFFFF0000;  // the game's copy
    t.copyPixels(dib.data(), 1, 1, 2, 2, icon.data(), true);
    CHECK_EQ(at(t, 2, 2), 0xFFFF0000u);
    t.takeChanged();
    CHECK(t.put(Rect{1, 1, 3, 3}, under));
    CHECK_EQ(at(t, 2, 2), 0xFF202020u);  // what was under the icon
    CHECK_EQ(at(t, 5, 5), 0xFF202020u);
    CHECK(t.takeChanged() == (Rect{2, 2, 6, 6}));
    CHECK(!t.put(Rect{0, 0, 3, 3}, under));  // another size: another twin by now - nothing
    CHECK(t.takeChanged().empty());
    t.keep(Rect{3, 3, 5, 5}, under);  // not inside the picture: nothing kept, nothing put
    CHECK(under.empty());
    CHECK(!t.put(Rect{3, 3, 5, 5}, under));
}

TEST(twin_hash_pixels_ignores_the_alpha_byte) {
    // 0.22.8: whether a place of a window still shows what it did when its AI icon comes back - the game sets the
    // alpha byte before every upload, so that does not count.
    std::vector<uint32_t> dib(16, 0xFF202020);
    const uint64_t h = hashPixels(dib.data(), 4, Rect{1, 1, 3, 3});
    dib[0] = 0xFF000000;  // outside
    CHECK(hashPixels(dib.data(), 4, Rect{1, 1, 3, 3}) == h);
    dib[5] = 0x00202020;  // inside, only the alpha byte
    CHECK(hashPixels(dib.data(), 4, Rect{1, 1, 3, 3}) == h);
    dib[10] = 0xFF202021;  // inside, a colour
    CHECK(hashPixels(dib.data(), 4, Rect{1, 1, 3, 3}) != h);
}

// 3.0.28-beta.43: paint as it was before its columns and rows were worked out once - the look must not move by a bit
namespace {
uint32_t overOnce(uint32_t src, uint32_t dst) {
    const uint32_t keep = 255 - (src >> 24);
    if (keep == 0) return src;
    if (src == 0) return dst;
    uint32_t out = 0;
    for (int s = 0; s < 32; s += 8)
        out |= std::min((src >> s & 255) + ((dst >> s & 255) * keep + 127) / 255, 255u) << s;
    return out;
}
void paintOnce(std::vector<uint32_t>& twin, int twinWidth, Rect t, const uint32_t* argb, int w, int h, bool overTwin) {
    const double sx = double(w) / double(t.width()), sy = double(h) / double(t.height());
    for (int ty = t.top; ty < t.bottom; ++ty) {
        const double y0 = double(ty - t.top) * sy, y1 = y0 + sy;
        for (int tx = t.left; tx < t.right; ++tx) {
            const double x0 = double(tx - t.left) * sx, x1 = x0 + sx;
            double acc[4] = {0, 0, 0, 0}, area = 0;
            for (int py = int(y0); py < std::min(h, int(std::ceil(y1))); ++py) {
                const double wy = std::min(y1, py + 1.0) - std::max(y0, double(py));
                if (wy <= 0) continue;
                for (int px = int(x0); px < std::min(w, int(std::ceil(x1))); ++px) {
                    const double wx = std::min(x1, px + 1.0) - std::max(x0, double(px));
                    if (wx <= 0) continue;
                    const uint32_t p = argb[size_t(py) * size_t(w) + size_t(px)];
                    const double f = wx * wy, a = double(p >> 24) / 255.0;
                    for (int c = 0; c < 3; ++c) acc[c] += f * a * double((p >> (8 * c)) & 255);
                    acc[3] += f * a;
                    area += f;
                }
            }
            uint32_t& d = twin[size_t(ty) * size_t(twinWidth) + size_t(tx)];
            if (area <= 0 || acc[3] <= 0) {
                if (!overTwin) d = 0;
                continue;
            }
            uint32_t src = uint32_t(std::lround(std::min(acc[3] / area, 1.0) * 255.0)) << 24;
            for (int c = 0; c < 3; ++c)
                src |= uint32_t(std::min<long>(std::lround(acc[c] / area), 255)) << (8 * c);
            d = overTwin ? overOnce(src, d) : src;
        }
    }
}
}  // namespace

TEST(twin_picture_paint_is_the_same_to_the_bit_as_one_texel_at_a_time) {
    uint32_t seed = 12345;
    const auto next = [&seed] { return seed = seed * 1664525u + 1013904223u; };
    const auto colour = [&next] {
        const uint32_t c = next() ^ (next() >> 13), kind = (next() >> 20) % 4;
        return kind == 0 ? 0u : kind == 1 ? c : (c | 0xFF000000u);
    };
    const double scales[] = {1.0, 1.25, 1.7544, 2.0, 3.0};
    const int sizes[][2] = {{24, 24}, {96, 96}, {75, 100}, {7, 3}, {300, 400}, {1, 1}};  // shrunk, enlarged, uneven
    int differ = 0;
    for (const double K : scales)
        for (const auto& size : sizes)
            for (const bool over : {false, true}) {
                std::vector<uint32_t> dib(40 * 30);
                for (uint32_t& v : dib) v = colour() | 0xFF000000u;
                TwinPicture t(dib.data(), 40, 30, K);
                std::vector<uint32_t> argb(size_t(size[0]) * size_t(size[1]));
                for (uint32_t& v : argb) v = colour();
                const Rect r{5, 3, 5 + 24, 3 + 20};
                const Rect in{twinEdge(r.left, K), twinEdge(r.top, K), twinEdge(r.right, K), twinEdge(r.bottom, K)};
                std::vector<uint32_t> want = t.twin();
                paintOnce(want, t.twinWidth(), in, argb.data(), size[0], size[1], over);
                t.paint(r, argb.data(), size[0], size[1], over);
                for (size_t i = 0; i < want.size(); ++i) differ += want[i] != t.twin()[i];
            }
    CHECK_EQ(differ, 0);
}

// 3.0.28-beta.50: a window's picture kept at the sizes it was painted in - the same pixels as worked out anew, by both
// ways of putting it there; no more sizes kept than kFittedMost
TEST(twin_a_picture_kept_at_its_size_paints_as_one_worked_out_anew) {
    const std::vector<uint32_t> dib(40 * 40, 0xFF336699u);
    uint32_t seed = 9;
    std::vector<uint32_t> art(48 * 36);
    for (uint32_t& p : art) {
        seed = seed * 1664525u + 1013904223u;
        p = seed % 5 ? seed ^ (seed << 11) : 0u;
    }
    std::vector<TwinPicture::Fitted> made;
    for (const bool over : {true, false})
        for (int at = 0; at < 9; ++at) {
            TwinPicture anew(dib.data(), 40, 40, 1.75), kept(dib.data(), 40, 40, 1.75);
            const Rect r{at, at * 2, at + 12 + at / 7, at * 2 + 9};
            anew.paint(r, art.data(), 48, 36, over);
            kept.paint(r, art.data(), 48, 36, over, &made);
            CHECK(anew.twin() == kept.twin());
            CHECK(anew.takeChanged() == kept.takeChanged());
        }
    CHECK(made.size() > 1 && made.size() <= TwinPicture::kFittedMost);
}
