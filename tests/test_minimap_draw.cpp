// 3.0.29-beta.45 (the code audit's task 7): the maps drawn by the card (core/minimap_draw) - the triangles drawn here
// by soft_raster, as the card draws them. The tests before beta.45 looked at the picture painted pixel by pixel
#include <algorithm>
#include <cmath>
#include <vector>

#include "core/live_picture.hpp"
#include "core/minimap_draw.hpp"
#include "core/minimap_proto.hpp"
#include "soft_raster.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

panel::Picture shown(const minimap::Drawn& d) {
    panel::Picture p;
    p.width = d.w, p.height = d.h;
    p.px.assign(size_t(d.w) * size_t(d.h), 0u);
    soft_raster::draw(p, d.still.points, d.still.indices, &d.sheet.picture());
    soft_raster::draw(p, d.turning.points, d.turning.indices, &d.sheet.picture());
    return p;
}

uint32_t at(const panel::Picture& p, float x, float y) {
    return p.px[size_t(int(y)) * size_t(p.width) + size_t(int(x))];
}

// The widest difference of a channel between two pictures of one size (-1: of another)
int apart(const panel::Picture& a, const panel::Picture& b) {
    if (a.width != b.width || a.height != b.height) return -1;
    int most = 0;
    for (size_t i = 0; i < a.px.size(); ++i)
        for (int sh = 0; sh <= 24; sh += 8)
            most = std::max(most, std::abs(int((a.px[i] >> sh) & 0xFF) - int((b.px[i] >> sh) & 0xFF)));
    return most;
}

// A map's picture no two places of which look alike
minimap::MapPicture coloured(int side) {
    std::vector<uint32_t> argb(size_t(side) * size_t(side));
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x)
            argb[size_t(y) * size_t(side) + size_t(x)] = 0xFF000000u | uint32_t(x * 200 / side + 20) << 16 |
                                                         uint32_t(y * 200 / side + 20) << 8 |
                                                         uint32_t((x * 7 + y * 13) % 97);
    return minimap::prepare(argb, side, side);
}

int sent(const LivePicture& p) {  // the pixels that would go to the card
    int n = 0;
    for (const Rect& r : p.changed) n += r.width() * r.height();
    return n;
}

}  // namespace

TEST(live_picture_keeps_what_was_painted_since) {
    LivePicture p;
    p.start(8, 4);
    const unsigned first = p.serial;
    CHECK(p.width == 8 && p.height == 4 && p.px.size() == 32 && p.changed.empty());
    p.px[size_t(1) * 8 + 2] = 0xFF112233u;
    p.px[size_t(2) * 8 + 3] = 0xFF445566u;
    p.touch(Rect{2, 1, 4, 3});
    p.touch(Rect{5, 5, 5, 9});  // nothing in it
    CHECK_EQ(p.changed.size(), size_t(1));
    std::vector<uint32_t> out;
    p.cut(p.changed[0], out);
    CHECK(out == (std::vector<uint32_t>{0xFF112233u, 0, 0, 0xFF445566u}));
    for (int i = 0; i < 40; ++i) p.touch(Rect{i % 7, i % 3, i % 7 + 1, i % 3 + 1});
    CHECK(p.changed.size() <= 24);  // many small ones: the one round them
    Rect all = p.changed.front();
    for (const Rect& r : p.changed) {
        all.left = std::min(all.left, r.left), all.top = std::min(all.top, r.top);
        all.right = std::max(all.right, r.right), all.bottom = std::max(all.bottom, r.bottom);
    }
    CHECK(all.left == 0 && all.top == 0 && all.right == 7 && all.bottom == 3);
    const unsigned second = p.serial;
    p.grow(6);  // higher: another picture, with what it had
    CHECK(second == first && p.serial != first && p.height == 6 && p.px.size() == 48 && p.changed.empty());
    CHECK(p.px[10] == 0xFF112233u && p.px[40] == 0);
    const unsigned third = p.serial;
    p.start(8, 4);
    CHECK(p.serial != third && p.changed.empty() && p.px[10] == 0);  // cleared
}

// The map's edge into the ground smooth and never pink; far out the picture's level whose pixels match the view's
TEST(minimap_draw_edges_smooth_and_far_levels) {
    // a field of green, the game's magenta round it with an upscale's pink between them
    std::vector<uint32_t> argb(64 * 64, 0xFFFF00FF);
    for (int y = 8; y < 56; ++y)
        for (int x = 8; x < 56; ++x) argb[size_t(y * 64 + x)] = 0xFF20A040;
    for (int i = 7; i < 57; ++i) argb[size_t(7 * 64 + i)] = argb[size_t(i * 64 + 7)] = 0xFFE628DC;  // pinkish
    const minimap::MapPicture field = minimap::prepare(argb, 64, 64);
    minimap::Scene sc;
    sc.picture = &field;
    sc.map = minimap::MapSize{64, 64};
    sc.showPlayer = false;
    minimap::Drawn d;
    minimap::drawBig(d, minimap::bigLayout(1920, 1080, 1.0f, sc.map), sc);
    int pink = 0, blend = 0;
    for (const uint32_t c : shown(d).px) {
        const int r = int((c >> 16) & 0xFF), g = int((c >> 8) & 0xFF), bl = int(c & 0xFF);
        pink += r > g + 40 && bl > g + 40 && r > 0x60;  // a pink tint anywhere
        blend += g > 0x30 && g < 0x90;                  // a step between the field and the ground
    }
    CHECK_EQ(pink, 0);
    CHECK(blend > 0);
    // a fine checkerboard far out: its average grey, no shimmer of whole black or white
    std::vector<uint32_t> board(512 * 512);
    for (int y = 0; y < 512; ++y)
        for (int x = 0; x < 512; ++x) board[size_t(y * 512 + x)] = (x + y) % 2 ? 0xFFFFFFFF : 0xFF000000;
    const minimap::MapPicture m = minimap::prepare(board, 512, 512);
    sc.picture = &m;
    sc.map = minimap::MapSize{128, 128};
    minimap::drawBig(d, minimap::bigLayout(400, 300, 1.0f, sc.map), sc);  // about 2 pixels a cell: 512 -> ~250
    int extreme = 0;
    for (const uint32_t c : shown(d).px) extreme += (c & 0xFF) < 0x40 || (c & 0xFF) > 0xC0;
    CHECK_EQ(extreme, 0);
}

// 3.0.13-beta.2, 3.0.29-beta.45: a step makes only the map's strips that came into sight - and the square is the one
// made whole, wherever one walks (by one of 255 at a few pixels of the corners' soft rim: their triangles cut at the
// joint); past the square's own size, for another zoom it is made whole
TEST(minimap_draw_a_step_makes_the_strips_in_sight) {
    const minimap::Layout L = minimap::layout(1920, 1080, 1.5f, false, 0, true);
    const minimap::MapPicture mp = coloured(256);
    minimap::Scene sc;
    sc.picture = &mp;
    sc.map = minimap::MapSize{300, 300};
    sc.player = minimap::Cell{150, 150};
    sc.marks = {minimap::Mark{minimap::Cell{140, 160}, 0x3B8AE0, minimap::Glyph::Dot, "A"}};
    minimap::Drawn walked;
    minimap::drawSquare(walked, L, sc);
    CHECK_EQ(walked.sheet.wholes(), 1);
    CHECK(sent(walked.sheet.picture()) > walked.w * walked.h);
    const int area = walked.w * walked.h;
    // right, up, left past where one began, down, aslant; a warp of twenty cells in it
    const int steps[][2] = {{1, 0},  {1, 0},  {0, 1},  {0, 1}, {-1, 0}, {-3, 0},
                            {-2, 2}, {0, -4}, {1, -1}, {20, 9}, {-5, 7}};
    for (const auto& by : steps) {
        walked.sheet.picture().changed.clear();
        sc.player.x += by[0], sc.player.y += by[1];
        minimap::drawSquare(walked, L, sc);
        CHECK_EQ(walked.sheet.wholes(), 1);
        if (std::abs(by[0]) + std::abs(by[1]) == 1) CHECK(sent(walked.sheet.picture()) < area / 20);
        minimap::Drawn anew;
        minimap::drawSquare(anew, L, sc);
        const int by255 = apart(shown(walked), shown(anew));
        CHECK(by255 == 0 || by255 == 1);
    }
    // many steps one way: the square goes round itself, more than once
    for (int i = 0; i < 90; ++i) {
        sc.player.x = 100 + i, sc.player.y = 200 - i;
        minimap::drawSquare(walked, L, sc);
    }
    minimap::Drawn anew;
    minimap::drawSquare(anew, L, sc);
    const int by255 = apart(shown(walked), shown(anew));
    CHECK(by255 == 0 || by255 == 1);
    const int before = walked.sheet.wholes();
    walked.sheet.picture().changed.clear();
    minimap::drawSquare(walked, L, sc);  // where one stood: nothing of the picture anew
    CHECK_EQ(sent(walked.sheet.picture()), 0);
    sc.cells = 60;
    minimap::drawSquare(walked, L, sc);
    CHECK_EQ(walked.sheet.wholes(), before + 1);  // another zoom
    sc.player = minimap::Cell{20, 280};
    minimap::drawSquare(walked, L, sc);
    CHECK_EQ(walked.sheet.wholes(), before + 2);  // farther than the square is wide
}

// 3.0.29-beta.45: shown at another size than its pixels' (a whole render scale), the square has no joint in it
TEST(minimap_draw_stretched_has_no_joint) {
    const minimap::Layout L = minimap::layout(1920, 1080, 1.0f, false, 0);
    const minimap::MapPicture mp = coloured(128);
    minimap::Scene sc;
    sc.picture = &mp;
    sc.map = minimap::MapSize{200, 200};
    sc.player = minimap::Cell{100, 100};
    minimap::Drawn d;
    d.stretched = true;
    minimap::drawSquare(d, L, sc);
    sc.player.x += 3;
    minimap::drawSquare(d, L, sc);
    CHECK_EQ(d.sheet.parts().size(), size_t(1));
    CHECK_EQ(d.sheet.wholes(), 2);
    d.stretched = false;
    sc.player.x += 3;
    minimap::drawSquare(d, L, sc);
    CHECK_EQ(d.sheet.parts().size(), size_t(2));  // the sides' joint
    CHECK_EQ(d.sheet.wholes(), 2);
}

// 3.0.23-beta.3 (R-ZUPEYR «перемістився з Альдебарана на Лютие ... а карта осталась Альдебарана»): each prepared
// picture has its own serial - the next map's, given the same memory, is not taken for the last one's
TEST(minimap_draw_follows_a_new_picture_in_the_old_memory) {
    const minimap::Layout L = minimap::layout(1920, 1080, 1.0f, false, 0, true);
    std::vector<uint32_t> red(64 * 64, 0xFFFF0000u), blue(64 * 64, 0xFF0000FFu);
    minimap::MapPicture mp = minimap::prepare(red, 64, 64);
    minimap::Scene sc;
    sc.picture = &mp;
    sc.map = minimap::MapSize{280, 280};
    sc.player = minimap::Cell{140, 140};
    minimap::Drawn d;
    minimap::drawSquare(d, L, sc);
    // the next map's picture, its pixels written into the same buffer (as the allocator may give it)
    const uint32_t* before = mp.levels.front().px.data();
    minimap::MapPicture next = minimap::prepare(blue, 64, 64);
    for (size_t i = 0; i < mp.levels.size() && i < next.levels.size(); ++i)
        std::copy(next.levels[i].px.begin(), next.levels[i].px.end(), mp.levels[i].px.begin());
    mp.serial = next.serial;
    CHECK(mp.levels.front().px.data() == before);
    minimap::drawSquare(d, L, sc);
    CHECK_EQ(d.sheet.wholes(), 2);  // made anew for the new picture
    const uint32_t c = at(shown(d), float(d.w) / 4, float(d.h) / 4);  // off the player's mark in the middle
    CHECK((c & 0xFF) > ((c >> 16) & 0xFF));                           // blue, not the old red
}

// 3.0.24-beta.55 (the audit 28.11, H4: the light minimap's sides near-black): the square's ground outside the map the
// look's (setGround) - the player at the map's corner, the square past the map's edges in it; the dark one's as before
TEST(minimap_draw_ground_outside_the_map_is_the_looks) {
    const std::vector<uint32_t> argb(32 * 32, 0xFF20A040);
    const minimap::MapPicture green = minimap::prepare(argb, 32, 32);
    const minimap::Layout L = minimap::layout(1280, 720, 1.0f, false, 0);
    minimap::Scene sc;
    sc.picture = &green;
    sc.map = minimap::MapSize{100, 40};  // wide and low: the whole of it seen, the square's top and bottom outside it
    sc.player = minimap::Cell{50, 20};
    sc.cells = 100;
    minimap::Drawn d;
    const auto outside = [&](uint32_t rgb) {
        minimap::drawSquare(d, L, sc);  // the same one both times: the ground's colour makes it anew
        int n = 0;
        for (const uint32_t c : shown(d).px) n += (c & 0xFFFFFF) == rgb;
        return n;
    };
    minimap::setGround(0xFFE9EDF3);
    CHECK(outside(0xE9EDF3) > 100);
    minimap::setGround(minimap::kDarkGround);
    CHECK(outside(minimap::kDarkGround & 0xFFFFFF) > 100);
    CHECK_EQ(minimap::ground(), minimap::kDarkGround);
}

// The corners cut round, soft by a pixel - of the map, of a mark there and of the way; the big map's square
TEST(minimap_draw_corners_are_round) {
    const minimap::Layout L = minimap::layout(1280, 720, 1.0f, false, 0);
    minimap::Scene sc;
    sc.map = minimap::MapSize{100, 100};
    sc.player = minimap::Cell{50, 50};
    sc.cells = 100;
    sc.marks = {minimap::Mark{minimap::Cell{0, 99}, 0xFF0000, minimap::Glyph::Spot, "A"}};  // in the corner
    sc.path = {minimap::Cell{0, 0}, minimap::Cell{50, 50}};                                 // from another one
    minimap::Drawn d;
    minimap::drawSquare(d, L, sc);
    const panel::Picture p = shown(d);
    const float w = float(d.w), h = float(d.h);
    for (const auto& c : {at(p, 0, 0), at(p, w - 1, 0), at(p, 0, h - 1), at(p, w - 1, h - 1)}) CHECK_EQ(c, 0u);
    for (const auto& c : {at(p, w / 2, 0), at(p, 0, h / 2), at(p, w - 1, h / 2), at(p, w / 2, h - 1), at(p, 4, 4)})
        CHECK_EQ(c >> 24, 0xFFu);
    int soft = 0;
    for (const uint32_t c : p.px) soft += c >> 24 > 0 && c >> 24 < 0xFF;
    CHECK(soft >= 16);
    minimap::drawBig(d, minimap::bigLayout(1280, 720, 1.0f, sc.map), sc);
    const panel::Picture big = shown(d);
    CHECK(at(big, 0, 0) >> 24 == 0xFF && at(big, float(d.w - 1), float(d.h - 1)) >> 24 == 0xFF);
}

// 3.0.18-beta.42: uaUI's big map - the map's square alone, as big as the big map's map box
TEST(minimap_draw_big_map_fills_its_box) {
    minimap::Scene sc;
    sc.map = minimap::MapSize{100, 100};
    sc.player = minimap::Cell{50, 50};
    const minimap::Big b = minimap::bigLayout(1920, 1080, 1.0f, sc.map);
    minimap::Drawn d;
    minimap::drawBig(d, b, sc);
    CHECK(d.w == int(b.map.w) && d.h == int(b.map.h) && d.player);
    int bare = 0;
    for (const uint32_t c : shown(d).px) bare += c >> 24 != 0xFF;
    CHECK_EQ(bare, 0);
}

TEST(minimap_draw_zones_and_no_player) {
    minimap::Scene sc;
    sc.map = minimap::MapSize{100, 100};
    sc.player = minimap::Cell{10, 10};
    sc.zones = {minimap::ZoneMark{minimap::Cell{70, 70}, 10, 10}};
    minimap::MapView m;
    m.w = m.h = 200;  // 2 px a cell
    minimap::Drawn d;
    minimap::drawView(d, m, sc);
    const panel::Picture with = shown(d);
    sc.showPlayer = false;
    minimap::drawView(d, m, sc);
    const panel::Picture without = shown(d);
    float x = 0, y = 0;
    minimap::cellToPanel(minimap::viewOf(m, sc.map), sc.map, sc.player, x, y);
    CHECK(at(with, x, y) != at(without, x, y));  // the player drawn on his own map only
    minimap::cellToPanel(minimap::viewOf(m, sc.map), sc.map, minimap::Cell{70, 70}, x, y);
    CHECK(at(without, x, y) != at(without, 100, 20));  // the zone tinted over the ground
}

// 3.0.11-beta.71: the arrow the way the character faces, not where the camera looks; without a facing the camera's
TEST(minimap_draw_the_arrow_faces_as_the_character) {
    const minimap::Layout L = minimap::layout(1280, 720, 1.0f, false, 0);
    minimap::Scene sc;
    sc.map = minimap::MapSize{100, 100};
    sc.player = minimap::Cell{50, 50};
    sc.viewFan = false;
    sc.lookX = 1;  // the camera east
    sc.headY = 1;  // facing north
    minimap::Drawn d;
    minimap::drawSquare(d, L, sc);
    const auto blue = [](uint32_t c) { return int(c & 0xFF) > int((c >> 16) & 0xFF) + 60; };
    panel::Picture p = shown(d);
    CHECK(blue(at(p, d.px, d.py - 5)) && !blue(at(p, d.px + 6, d.py)));
    sc.headY = 0;
    minimap::turn(d, sc);
    p = shown(d);
    CHECK(!blue(at(p, d.px, d.py - 6)) && blue(at(p, d.px + 5, d.py)));
    sc.lookX = 0;  // neither known: a white dot
    minimap::turn(d, sc);
    CHECK_EQ(at(shown(d), d.px, d.py) & 0xFFFFFF, 0xFFFFFFu);
}

// 3.0.19-beta.35 (the 3D view's concept: «Миникарта с конусом взгляда»): the camera's fan as wide as the view - the
// game's own 38 degrees each way, the 3D view's own field of view (Scene::fanHalf) when wider
TEST(minimap_draw_fan_as_wide_as_the_view) {
    const minimap::Layout L = minimap::layout(1280, 720, 1.0f, false, 0);
    const std::vector<uint32_t> argb(4, 0xFF404040);
    const minimap::MapPicture grey = minimap::prepare(argb, 2, 2);
    minimap::Scene sc;
    sc.picture = &grey;
    sc.map = minimap::MapSize{100, 100};
    sc.player = minimap::Cell{50, 50};
    sc.lookY = 1;  // the camera north
    minimap::Drawn d;
    minimap::drawSquare(d, L, sc);
    const panel::Picture game = shown(d);
    sc.fanHalf = 0.9f;  // 52 degrees each way
    minimap::turn(d, sc);
    const panel::Picture wide = shown(d);
    const float qx = d.px + 12.0f * 0.7071f, qy = d.py - 12.0f * 0.7071f;  // 45 degrees east of north
    CHECK(at(game, qx, qy) != at(wide, qx, qy));                           // the wider fan reaches it
    CHECK(at(game, d.px, d.py - 14) != 0xFF404040u);                       // ahead: in both
    CHECK(std::fabs(minimap::Scene{}.fanHalf - 0.66f) < 1e-6f);
}

// 3.0.29-beta.45: the camera turned - the fan and the arrow alone made again, nothing of the picture; the words'
// grounds stay over them
TEST(minimap_draw_a_turn_makes_the_player_alone) {
    minimap::Scene sc;
    sc.map = minimap::MapSize{100, 100};
    sc.player = minimap::Cell{50, 50};
    sc.lookY = 1;
    sc.marks = {minimap::Mark{minimap::Cell{52, 52}, 0x3B8AE0, minimap::Glyph::Kafra, "Kafra"}};
    sc.hoverMark = 0;  // its name on the big map
    const minimap::Big b = minimap::bigLayout(1280, 720, 1.0f, sc.map);
    minimap::Drawn d;
    minimap::drawBig(d, b, sc);
    CHECK(!d.labels.empty());
    const unsigned made = d.made, turned = d.turned;
    const size_t points = d.still.points.size();
    const panel::Picture before = shown(d);
    d.sheet.picture().changed.clear();
    minimap::Scene looks;
    looks.lookX = 1;
    minimap::turn(d, looks);
    CHECK(d.made == made && d.turned == turned + 1 && d.still.points.size() == points);
    CHECK_EQ(sent(d.sheet.picture()), 0);
    const panel::Picture after = shown(d);
    CHECK(apart(before, after) > 60);
    minimap::Drawn anew;
    sc.lookX = 1, sc.lookY = 0;
    minimap::drawBig(anew, b, sc);
    CHECK_EQ(apart(after, shown(anew)), 0);
}

// 3.0.29-beta.45: marks that look alike are one sign of the sheet, painted once; one that looks another way - its face
// painted anew at the same address too - is a sign of its own
TEST(minimap_draw_each_sign_painted_once) {
    const minimap::Layout L = minimap::layout(1280, 720, 1.0f, false, 0);
    panel::Picture face;
    face.width = face.height = 24;
    face.px.assign(24 * 24, 0xFFC08040u);
    minimap::Scene sc;
    sc.map = minimap::MapSize{100, 100};
    sc.player = minimap::Cell{50, 50};
    sc.cells = 100;
    for (int i = 0; i < 6; ++i)
        sc.marks.push_back(minimap::Mark{minimap::Cell{10 + i * 14, 80}, 0x3B8AE0, minimap::Glyph::Dot, "NPC"});
    sc.marks.push_back(minimap::Mark{minimap::Cell{20, 20}, 0, minimap::Glyph::Member, "Friend"});
    sc.marks.back().picture = &face;
    minimap::Drawn d;
    minimap::drawSquare(d, L, sc);
    const auto again = [&] {
        d.sheet.picture().changed.clear();
        minimap::drawSquare(d, L, sc);
        return sent(d.sheet.picture());
    };
    CHECK_EQ(again(), 0);
    std::swap(sc.marks[0].cell, sc.marks[3].cell);
    sc.marks[1].cell.y = 60;
    CHECK_EQ(again(), 0);  // the marks moved: their signs are there
    const panel::Picture before = shown(d);
    std::fill(face.px.begin(), face.px.end(), 0xFF40C080u);
    CHECK(again() > 0);
    CHECK(apart(before, shown(d)) > 60);
    sc.marks.back().dead = true;
    CHECK(again() > 0);
    CHECK_EQ(again(), 0);
}

// 3.0.29-beta.45: more signs than there is room for - the ones not used let go, then more room made; none is lost
TEST(minimap_draw_room_for_all_the_signs) {
    const minimap::Layout L = minimap::layout(1280, 720, 1.0f, false, 0);
    minimap::Scene sc;
    sc.map = minimap::MapSize{100, 100};
    sc.player = minimap::Cell{50, 50};
    sc.cells = 100;
    sc.showPlayer = false;
    minimap::Drawn d;
    const auto all = [&](uint32_t from) {
        sc.marks.clear();
        for (int i = 0; i < 100; ++i)  // the server's marks (each a colour of its own)
            sc.marks.push_back(minimap::Mark{minimap::Cell{5 + i % 10 * 10, 5 + i / 10 * 10},
                                             from + uint32_t(i) * 0x010100u, minimap::Glyph::Spot, "x"});
        minimap::drawSquare(d, L, sc);
        minimap::Drawn anew;
        minimap::drawSquare(anew, L, sc);
        return apart(shown(d), shown(anew));
    };
    CHECK_EQ(all(0x000040), 0);
    CHECK_EQ(d.sheet.wholes(), 1);  // the map's pixels stayed while the room grew
    const int high = d.sheet.picture().height;
    CHECK(high > d.h + 1 + 64);
    int seen = 0;
    const panel::Picture p = shown(d);
    const minimap::View v = minimap::view(sc.map, sc.player, sc.cells, int(L.map.w));
    for (const minimap::Mark& m : sc.marks) {
        float x = 0, y = 0;
        minimap::cellToPanel(v, sc.map, m.cell, x, y);
        const uint32_t c = at(p, x, y);
        seen += int((c >> 8) & 0xFF) + int(c & 0xFF) + int(c >> 16 & 0xFF) > 0x180;  // its white middle
    }
    CHECK_EQ(seen, 100);
    for (uint32_t i = 1; i < 6; ++i) CHECK_EQ(all(0x000040 + i * 9), 0);  // other ones: the last ones' places
    CHECK_EQ(d.sheet.picture().height, high);
}

// The way: its gold as wide everywhere, over a dark edge, its turns round; a way of one cell or of none is not drawn
TEST(minimap_draw_the_way_is_one_line) {
    const minimap::Layout L = minimap::layout(1920, 1080, 2.0f, false, 0);
    minimap::Scene sc;
    sc.map = minimap::MapSize{100, 100};
    sc.player = minimap::Cell{50, 50};
    sc.cells = 100;
    sc.showPlayer = false;
    minimap::Drawn d;
    minimap::drawSquare(d, L, sc);
    const panel::Picture bare = shown(d);
    sc.path = {minimap::Cell{20, 20}};
    minimap::drawSquare(d, L, sc);
    CHECK_EQ(apart(bare, shown(d)), 0);
    sc.path.clear();
    for (int x = 20; x <= 70; ++x) sc.path.push_back(minimap::Cell{x, 20});  // cell by cell, then up
    for (int y = 21; y <= 70; ++y) sc.path.push_back(minimap::Cell{70, y});
    minimap::drawSquare(d, L, sc);
    const panel::Picture p = shown(d);
    const minimap::View v = minimap::view(sc.map, sc.player, sc.cells, int(L.map.w));
    const auto gold = [](uint32_t c) {
        return std::abs(int((c >> 16) & 0xFF) - int((minimap::kRouteRgb >> 16) & 0xFF)) < 6 &&
               std::abs(int(c & 0xFF) - int(minimap::kRouteRgb & 0xFF)) < 6;
    };
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    minimap::cellToPanel(v, sc.map, minimap::Cell{20, 20}, x0, y0);
    minimap::cellToPanel(v, sc.map, minimap::Cell{70, 20}, x1, y1);
    int least = 99, most = 0;
    for (int x = int(x0) + 2; x < int(x1) - 8; ++x) {
        int wide = 0;
        for (int y = int(y0) - 8; y <= int(y0) + 8; ++y) wide += gold(at(p, float(x), float(y)));
        least = std::min(least, wide), most = std::max(most, wide);
    }
    CHECK(least >= 4 && most - least == 0);  // no notch where the cells meet
    CHECK(gold(at(p, x1, y1)));              // the turn
}
