// 3.0.11-beta.216 (the owner: «в интерфейсе нету управления наемниками»): the hired mercenary's block under the
// character block / the party's panel - its kind and level, its name, HP and SP bars, the contract's time left and its
// loyalty; a click opens or closes its window (the game's Ctrl+R one, win/companion_window)
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/merc_block.hpp"
#include "core/settings/strings.hpp"
#include "plex_face.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(merc_block_time_left) {
    const std::string m = "ще {1} хв", h = "ще {1} год {2} хв";
    CHECK_EQ(mercblock::leftText(23 * 60 + 10, m, h), std::string("ще 24 хв"));  // a started minute counts
    CHECK_EQ(mercblock::leftText(59, m, h), std::string("ще 1 хв"));
    CHECK_EQ(mercblock::leftText(3600 + 5 * 60, m, h), std::string("ще 1 год 05 хв"));
    CHECK_EQ(mercblock::leftText(0, m, h), std::string());   // ended
    CHECK_EQ(mercblock::leftText(-30, m, h), std::string());
    CHECK(mercblock::ending(4 * 60) && !mercblock::ending(6 * 60) && !mercblock::ending(0));  // under 5 minutes
}

TEST(merc_block_layout_and_hit) {
    const mercblock::Layout L = mercblock::layout(10, 200, 220, 1.0f);
    CHECK(L.x == 10 && L.y == 200 && L.w == 220 && L.h > 60 && L.h < 120);
    CHECK(L.hp.w > 100 && L.sp.w == L.hp.w && L.sp.y > L.hp.y);
    CHECK(mercblock::hit(L, L.glass.x + 5, L.glass.y + 5) && !mercblock::hit(L, -1, 5));
    const mercblock::Layout big = mercblock::layout(10, 200, 0, 1.5f);  // no width given: its own
    CHECK(big.w > 200 && big.h > L.h);
    // 3.0.29-beta.59: under a narrow block (the character's folded to its icon) its own width, the words side by side
    const mercblock::Layout folded = mercblock::layout(0, 168, 149, 1.6f);
    CHECK_EQ(folded.w, 352);
    CHECK(folded.kind.w > 150 && folded.kind.x + folded.kind.w <= folded.level.x + 0.5f);
    CHECK(folded.name.w > 120 && folded.name.x + folded.name.w <= folded.hpText.x + 0.5f);
    CHECK_EQ(mercblock::layout(0, 168, 400, 1.6f).w, 400);  // a wider one: as wide
}

// 3.0.29-beta.86: it stands by the party's panel, else by the character block - under it as ever; put at the screen's
// foot by the player, that one sent it out of the picture
TEST(merc_block_stands_by_its_panel_on_the_screen) {
    using hudlayout::Box;
    const int W = 1920, floor = 1040;
    const auto apart = [](const mercblock::Layout& L, const Box& b) {
        return b.w <= 0 || L.x + L.w <= b.x || b.x + b.w <= L.x || L.y + L.h <= b.y || b.y + b.h <= L.y;
    };
    const Box none, block{10, 10, 372, 320}, party{10, 338, 230, 200};
    for (const float s : {1.0f, 1.14f, 1.75f}) {
        const int gap = int(std::lround(8 * s)), edge = int(std::lround(10 * s));
        mercblock::Layout L = mercblock::beside(block, none, s, W, floor);
        CHECK(L.x == 10 && L.y == 330 + gap && L.w == std::max(372, int(std::ceil(220 * s))));
        L = mercblock::beside(party, block, s, W, floor);
        CHECK(L.x == 10 && L.y == 538 + gap);
        L = mercblock::beside(none, none, s, W, floor);  // neither of them: the corner
        CHECK(L.x == edge && L.y == edge);
        const Box low{10, 966, 270, 74};  // the block folded, at the foot: over it
        L = mercblock::beside(low, none, s, W, floor);
        CHECK(L.x == 10 && L.y + L.h == 966 - gap);
        const Box above{10, 966 - gap - 200, 230, 200};  // the party's panel stands over it: over that one too
        L = mercblock::beside(above, low, s, W, floor);
        CHECK(L.x == 10 && L.y + L.h == above.y - gap);
        const Box middle{10, 700, 270, 74}, over{10, 392, 230, 300};  // no room between the two: under both
        L = mercblock::beside(over, middle, s, W, floor);
        CHECK(L.x == 10 && L.y == 774 + gap);
        L = mercblock::beside(Box{W - 93, 10, 93, 93}, none, s, W, floor);  // the icon in the right corner
        CHECK(L.x + L.w == W && L.y == 103 + gap);
        const Box tall{10, 338, 230, 690};  // a party down to the foot: beside it, not out of the picture
        L = mercblock::beside(tall, block, s, W, floor);
        CHECK(apart(L, tall) && apart(L, block) && L.y >= 0 && L.y + L.h <= floor && L.x >= 0 && L.x + L.w <= W);
    }
}

// 3.0.29-beta.88 (seen live): with the character block at the screen's right foot it stood over the buffs there -
// beside its panel it keeps clear of the other parts shown, and goes back once its own place has been clear for long
TEST(merc_block_stands_clear_of_the_other_parts) {
    using hudlayout::Box;
    constexpr int W = 1400, floor = 734;
    const Box block{1064, 587, 336, 74}, none{}, buffs{1340, 480, 50, 84}, chat{10, 532, 520, 192};
    const auto apart = [](const mercblock::Layout& a, const Box& b) {
        return a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y;
    };
    hudlayout::Aside aside;
    const auto at = [&](const std::vector<Box>& shown, uint64_t ms) {
        return mercblock::placed(aside, block, none, shown, 1.14f, W, floor, ms);
    };
    const mercblock::Layout own = mercblock::beside(block, none, 1.14f, W, floor);
    CHECK(!apart(own, buffs));
    mercblock::Layout L = at({block, chat}, 1000);  // nothing there: beside the block
    CHECK(L.x == own.x && L.y == own.y && L.w == own.w && L.h == own.h);
    L = at({block, chat, buffs}, 1100);
    CHECK(apart(L, block) && apart(L, buffs) && apart(L, chat));
    CHECK(L.x >= 0 && L.y >= 0 && L.x + L.w <= W && L.y + L.h <= floor && L.w == own.w && L.h == own.h);
    const int x = L.x, y = L.y;
    L = at({block, chat}, 5000);  // the buffs over: it waits, a new one is not to send it about
    CHECK(L.x == x && L.y == y);
    L = at({block, chat}, 11200);
    CHECK(L.x == own.x && L.y == own.y);
}

// 3.0.29-beta.89 (seen live on beta.88): folded or dragged away, the character block left the mercenary's where it had
// been for ten seconds, at the other side of the screen - it goes along with the panel it stands by, at once
TEST(merc_block_goes_along_with_its_panel) {
    using hudlayout::Box;
    constexpr int W = 1400, floor = 734;
    const Box folded{10, 10, 336, 74}, unfolded{10, 10, 372, 346}, foot{1064, 587, 336, 74}, none{};
    const Box buffs{1340, 480, 50, 84}, chat{10, 532, 520, 192};
    const auto apart = [](const mercblock::Layout& a, const Box& b) {
        return a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y;
    };
    hudlayout::Aside aside;
    uint64_t ms = 1000;
    const auto at = [&](const Box& by) {
        return mercblock::placed(aside, by, none, {buffs, chat}, 1.14f, W, floor, ms += 16);
    };
    const auto usual = [&](const Box& by) {
        const mercblock::Layout L = at(by), own = mercblock::beside(by, none, 1.14f, W, floor);
        return L.x == own.x && L.y == own.y && L.w == own.w && L.h == own.h;
    };
    CHECK(usual(unfolded) && usual(folded) && usual(unfolded));
    mercblock::Layout L = at(foot);
    CHECK(apart(L, buffs) && apart(L, foot));
    CHECK(usual(folded));  // dragged home: with it
    for (int x = 1064; x > 700; x -= 7) {  // dragged along the foot: by it all the way, clear of the others
        const Box by{x, 587, 336, 74};
        L = at(by);
        CHECK(apart(L, buffs) && apart(L, by) && L.y < by.y && std::abs(L.x - x) <= 336);
    }
    CHECK(usual(Box{700, 587, 336, 74}));
    hudlayout::Aside full;  // no clear place by it, and none to be looked for a while - but with the panel moved
    L = mercblock::placed(full, foot, none, {Box{0, 0, W, floor}}, 1.14f, W, floor, 1000);
    CHECK(!apart(L, buffs));
    L = mercblock::placed(full, Box{1063, 587, 336, 74}, none, {buffs, chat}, 1.14f, W, floor, 1016);
    CHECK(apart(L, buffs));
    hudlayout::Aside fold;  // the panel's corner where it was, its size another
    L = mercblock::placed(fold, unfolded, none, {Box{10, 360, 372, 170}}, 1.14f, W, floor, 1000);
    CHECK(apart(L, Box{10, 360, 372, 170}));
    L = mercblock::placed(fold, folded, none, {Box{10, 360, 372, 170}}, 1.14f, W, floor, 1016);
    CHECK(L.x == 10 && L.y == mercblock::beside(folded, none, 1.14f, W, floor).y);
    hudlayout::Aside under;  // moved out of another's way, not over the panel it stands by: that is none of `shown`
    const Box list{10, 150, 372, 300};
    L = mercblock::placed(under, folded, none, {list}, 1.14f, W, floor, 1000);
    CHECK(apart(L, folded) && apart(L, list));
    const Box party{10, 10, 372, 100}, block{400, 90, 336, 120};  // nor over the other of the two
    L = mercblock::placed(under, party, block, {Box{10, 130, 372, 600}}, 1.14f, W, floor, 2000);
    CHECK(apart(L, party) && apart(L, block) && apart(L, Box{10, 130, 372, 600}));
}

// 3.0.29-beta.81: «Mercenary swordsman» lost its last letter beside the level - every kind's title and the highest
// level of the server's mercenaries have room in each language, two pixels more: Windows sets a letter at whole ones
TEST(merc_block_its_title_has_room) {
    using settings::Lang;
    using settings::Text;
    const mercblock::Layout L = mercblock::layout(0, 0, 0, 1.0f);
    for (const Lang l : {Lang::En, Lang::Uk, Lang::Ru}) {
        for (const Text kind : {Text::MercArcher, Text::MercSpearman, Text::MercSwordsman})
            CHECK(plexface::width(settings::tr(l, kind), 12, true) + 2 <= L.kind.w);
        const std::string level = settings::fmt(settings::tr(l, Text::MercLevelShort), {"99"});
        CHECK(plexface::width(level, 11, false) + 2 <= L.level.w);
    }
}

TEST(merc_block_picture_and_words) {
    const mercblock::Layout L = mercblock::layout(0, 0, 220, 1.0f);
    mercblock::Info i;
    i.kind = companion::Kind::Archer;
    i.name = "Rowan";
    i.level = 5;
    i.hp = 300;
    i.maxHp = 1200;
    i.sp = 50;
    i.maxSp = 100;
    i.secondsLeft = 3 * 60;
    i.loyalty = 12;
    mercblock::Texts t;
    t.kinds[0] = "Найманець-лучник";
    t.level = "Рв. {1}";
    t.left = "ще 3 хв";
    t.loyalty = "Вірність";
    const std::vector<mercblock::Words> w = mercblock::words(L, i, t);
    const auto has = [&](const std::string& x) {
        return std::any_of(w.begin(), w.end(), [&](const mercblock::Words& y) { return y.text == x; });
    };
    CHECK(has("Найманець-лучник") && has("Rowan") && has("Рв. 5") && has("ще 3 хв") && has("300 / 1200") &&
          has("Вірність 12"));
    const auto ends = std::find_if(w.begin(), w.end(), [](const mercblock::Words& y) { return y.text == "ще 3 хв"; });
    CHECK(ends != w.end() && ((ends->rgb >> 16) & 0xFF) > ((ends->rgb >> 8) & 0xFF));  // ending: warm
}
