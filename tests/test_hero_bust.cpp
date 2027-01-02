// 3.0.29-beta.90 (the owner 2.01.2027 of what is inside the circle: «Персонаж», its hat over the ring): the character
// to the chest as its circle shows it (core/hero_bust), cut from the game's sprites and stood in the circle
#include <algorithm>
#include <cmath>
#include <set>
#include <vector>

#include "core/hero_bust.hpp"
#include "test.hpp"

using namespace uagfx;
using herobust::Bust;
using herobust::Figure;
using herocircle::Figures;

namespace {

spritefile::Image plate(int w, int h, uint32_t argb) {
    return {w, h, std::vector<uint32_t>(size_t(w) * size_t(h), argb)};
}

// One picture in every frame of every action, its middle `up` over its feet or its neck; `n` frames an action
struct Doll {
    spritefile::Sprite sprite;
    spritefile::Act act;

    Doll(int w, int h, uint32_t argb, int up, size_t n) {
        sprite.palette.push_back(plate(w, h, argb));
        spritefile::Layer l;
        l.index = 0, l.y = -up;
        spritefile::Frame f;
        f.layers.push_back(l);
        f.anchors.push_back({0, 0});
        act.actions.assign(104, std::vector<spritefile::Frame>(n, f));
    }
    herobust::Piece piece() const { return {&sprite, &act, {}}; }
};

// A body, a head 30 over its feet; its neck goes aside in the frames of a blow and down in a spell's
struct Hero {
    Doll body{24, 30, 0xFF2040C0, 15, 10}, head{18, 18, 0xFFE0B090, 9, 3}, hat{30, 24, 0xFFFFD020, 26, 3};
    Hero() {
        for (auto& action : body.act.actions)
            for (auto& f : action) f.anchors[0] = {0, -30};
        for (auto& f : body.act.actions[48]) f.anchors[0] = {25, -12};
        for (auto& f : body.act.actions[96]) f.anchors[0] = {-4, -38};
    }
    Figure figure(bool hatted) const {
        Figure f;
        f.body = body.piece(), f.head = head.piece();
        if (hatted) f.top = hat.piece();
        return f;
    }
};

uint32_t pixel(const Figures& f, int cell, int x, int y) {
    const int left = cell % f.across * (f.side + 1), top = cell / f.across * (f.side + 1);
    return f.picture.px[size_t(top + y) * size_t(f.picture.width) + size_t(left + x)];
}
// The pixels of a cell past the hole it looks out of: how many over the circle's middle, how many under it
struct Past {
    int over = 0, under = 0;
};
Past pastHole(const Figures& f, int cell, CircleLook look) {
    Past p;
    const float half = float(f.side) / 2, r = herocircle::holeOf(look).r * f.unit + 1;
    for (int y = 0; y < f.side; ++y)
        for (int x = 0; x < f.side; ++x)
            if (pixel(f, cell, x, y) >> 24 > 24 && std::hypot(float(x) + 0.5f - half, float(y) + 0.5f - half) > r)
                ++(float(y) < half ? p.over : p.under);
    return p;
}

const CircleLook kLooks[] = {CircleLook::Orb, CircleLook::Arcs, CircleLook::Glass};

}  // namespace

TEST(hero_bust_has_a_cell_for_every_picture) {
    const Hero hero;
    Bust bust;
    CHECK(herobust::cut(hero.figure(true), bust));
    CHECK_EQ(bust.counts.stand, 3);  // the head's looks about it
    CHECK(bust.counts.ready > 0 && bust.counts.ready <= 8);  // ten frames: by every second
    CHECK(bust.counts.hurt > 0 && bust.counts.hurt <= 8 && bust.counts.cast > 0 && bust.counts.cast <= 8);
    CHECK_EQ(bust.cells.size() + 1, size_t(bust.counts.all()));  // the fallen one is made with the circle's
}

// In a blow the game moves the head 25 pixels aside and 18 down: in the circle two units at most
TEST(hero_bust_keeps_the_head_in_the_middle) {
    const Hero hero;
    Bust bust;
    CHECK(herobust::cut(hero.figure(false), bust));
    for (const herobust::Cell& c : bust.cells) {
        int left = 1 << 20, right = -left, top = left, bottom = right;
        for (int y = 0; y < c.im.h; ++y)
            for (int x = 0; x < c.im.w; ++x)
                if (c.head[size_t(y) * size_t(c.im.w) + size_t(x)] > 127)
                    left = std::min(left, x), right = std::max(right, x + 1), top = std::min(top, y),
                    bottom = std::max(bottom, y + 1);
        CHECK(std::abs(c.left * 2 + left + right) <= 8 && std::abs(c.top * 2 + top + bottom) <= 8);
        CHECK(std::fabs(c.dx) <= 2.2f && std::fabs(c.dy) <= 2.2f);
    }
    const int hurt = bust.counts.stand + bust.counts.ready;
    CHECK(bust.cells[0].dx == 0 && bust.cells[size_t(hurt)].dx == 2.2f && bust.cells[size_t(hurt)].dy == 2.2f);
}

TEST(hero_bust_the_hat_alone_goes_over_the_rim) {
    Hero hero;
    for (auto& action : hero.body.act.actions)  // a mount: wide, tall wings beside the head
        for (auto& f : action) f.layers[0].scaleX = 3.4f, f.layers[0].scaleY = 2.2f;
    Bust bust;
    CHECK(herobust::cut(hero.figure(true), bust));
    for (const CircleLook look : kLooks)
        for (const float unit : {1.0f, 2.8f}) {
            const Figures with = herobust::stand(bust, look, true, unit);
            const Figures without = herobust::stand(bust, look, false, unit);
            CHECK_EQ(with.side, 2 * int(std::lround(31 * unit)));
            CHECK(with.counts.all() == bust.counts.all() && with.unit == unit && !with.art);
            int over = 0;
            for (int i = 0; i < with.counts.all(); ++i) {
                const Past a = pastHole(with, i, look), b = pastHole(without, i, look);
                over += a.over;
                CHECK(a.under == 0 && b.under == 0 && b.over == 0);
                // what is past it is the hat's alone: none of it at the sides, where the wings are
                const int mid = with.side / 2;
                CHECK(pixel(with, i, 0, mid) >> 24 == 0 && pixel(with, i, with.side - 1, mid) >> 24 == 0);
            }
            CHECK(over > 0);
        }
}

// Long ears hang beside the chest: over the rim a hat goes over the circle's middle alone
TEST(hero_bust_what_hangs_down_stays_within) {
    Hero hero;
    hero.hat = Doll(56, 56, 0xFFFFD020, 9, 3);
    Bust bust;
    CHECK(herobust::cut(hero.figure(true), bust));
    for (const CircleLook look : kLooks) {
        const Figures f = herobust::stand(bust, look, true, 2.8f);
        const Past p = pastHole(f, 0, look);
        CHECK(p.over > 0 && p.under == 0);
    }
}

// Nothing of a hat past the circle's own square: the owner's stands in the screen's corner
TEST(hero_bust_the_tallest_hat_is_whole) {
    Hero hero;
    hero.hat = Doll(60, 44, 0xFFFFD020, 30, 3);
    Bust bust;
    CHECK(herobust::cut(hero.figure(true), bust));
    CHECK(bust.high > 35 && bust.left >= 29 && bust.right >= 29);
    const Figures f = herobust::stand(bust, CircleLook::Orb, true, 4);
    for (int i = 0; i < f.counts.all(); ++i)
        for (int x = 0; x < f.side; ++x) CHECK(pixel(f, i, x, 0) >> 24 < 90);  // its shadow at the most
}

TEST(hero_bust_the_fallen_is_grey) {
    const Hero hero;
    Bust bust;
    CHECK(herobust::cut(hero.figure(true), bust));
    const Figures f = herobust::stand(bust, CircleLook::Orb, true, 2);
    const int last = f.counts.all() - 1;
    int seen = 0, coloured = 0, wrong = 0;
    for (int i = 0; i <= last; ++i)
        for (int y = 0; y < f.side; ++y)
            for (int x = 0; x < f.side; ++x) {
                const uint32_t c = pixel(f, i, x, y);
                const int a = int(c >> 24), r = int(c >> 16 & 255), g = int(c >> 8 & 255), b = int(c & 255);
                wrong += r > a || g > a || b > a;
                const bool colour = std::abs(r - g) > 1 || std::abs(g - b) > 1;
                if (i == last) seen += a > 200, coloured += colour;
            }
    CHECK(seen > 200 && coloured == 0 && wrong == 0);
}

// A class' portrait fills the hole, in the ball a smaller round: the liquid is seen about it
TEST(hero_bust_a_portrait_fills_the_hole) {
    panel::Picture art;
    art.width = art.height = 120;
    art.px.assign(120 * 120, 0xFF80A0C0);
    for (const CircleLook look : kLooks) {
        const Figures f = herobust::portrait(art, look, 2.8f);
        CHECK(f.art && f.counts.all() == 2 && f.side == 2 * int(std::lround(31 * 2.8f)));
        const float r = look == CircleLook::Orb ? herocircle::kOrbArt : herocircle::holeOf(look).r;
        const int mid = f.side / 2;
        CHECK_EQ(pixel(f, 0, mid, mid), 0xFF80A0C0u);
        CHECK(pixel(f, 0, mid + int(r * 2.8f) - 3, mid) >> 24 > 250 && pixel(f, 0, mid + int(r * 2.8f) + 3, mid) == 0);
        const int aslant = int(r * 2.8f * 0.85f);  // its corners cut: a round
        CHECK(pixel(f, 0, mid + aslant, mid + aslant) == 0 && pixel(f, 0, mid - aslant, mid - aslant) == 0);
    }
    CHECK(herobust::portrait({}, CircleLook::Orb, 2).picture.px.empty());
    CHECK(herobust::portrait(art, CircleLook::Plain, 2).picture.px.empty());
}

TEST(hero_bust_reads_only_what_it_shows) {
    Hero hero;
    hero.head.sprite.palette.assign(9, plate(18, 18, 0xFFE0B090));
    for (const auto& [action, picture] : {std::pair<size_t, int>{0, 1}, {32, 4}, {48, 1}, {96, 8}, {16, 5}})
        for (auto& f : hero.head.act.actions[action]) f.layers[0].index = picture;
    const std::vector<int> used = herobust::usedOf(hero.head.sprite, hero.head.act);
    CHECK(std::set<int>(used.begin(), used.end()) == (std::set<int>{1, 4, 8}) && used.size() == 3);
}

TEST(hero_bust_without_a_head_is_none) {
    const Hero hero;
    Bust bust;
    Figure f = hero.figure(true);
    f.head = {};
    CHECK(!herobust::cut(f, bust) && bust.cells.empty());
    CHECK(herobust::stand(bust, CircleLook::Orb, true, 2).picture.px.empty());
    f = hero.figure(true);
    f.body = {};  // no body to be had: the head alone
    CHECK(herobust::cut(f, bust) && bust.counts.stand == 3);
}
