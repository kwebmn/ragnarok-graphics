// 3.0.11-beta.38: the target's card (core/target_card) - its place at the top middle, its details, the mouse over
// it, what hurts and heals a monster by the server's element table
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/reference_pages.hpp"
#include "core/hunt_stats.hpp"
#include "core/target_card.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

bool inside(const panel::Box& outer, const panel::Box& inner) {
    return inner.x >= outer.x - 1e-3f && inner.y >= outer.y - 1e-3f && inner.x + inner.w <= outer.x + outer.w + 1e-3f &&
           inner.y + inner.h <= outer.y + outer.h + 1e-3f;
}

targetcard::Data zombie() {
    targetcard::Data d;
    d.mob = 1015;
    d.name = "Zombie";
    d.level = 15;
    d.element = "Undead 1";
    d.elementRgb = 0x8C7BB5;
    d.kind = "Undead \xC2\xB7 Medium";
    d.numbers = "HP 534 \xC2\xB7 Base 50 \xC2\xB7 Job 33";
    d.weak = "Holy 150 %";
    d.heals = "Poison, Dark";
    return d;
}

targetcard::Texts texts() { return targetcard::Texts{"Слабкий до: {1}", "Лікують: {1}", "Картка в довіднику"}; }

}  // namespace

TEST(target_card_weakness) {
    // the server's table: each named weak element hurts it as much as named, from 150 %, the most first; the healing
    // ones below 0
    for (const int element : {0, 3, 7, 9})
        for (int level = 1; level <= 4; ++level) {
            const targetcard::Weakness w = targetcard::weakness(element, level, 10);
            for (size_t i = 0; i < w.weak.size(); ++i) {
                CHECK(w.weak[i].second >= 150 && refpages::elementDamage(w.weak[i].first, element, level) ==
                                                     w.weak[i].second);
                if (i) CHECK(w.weak[i].second <= w.weak[i - 1].second);
            }
            for (const int h : w.heals) CHECK(refpages::elementDamage(h, element, level) < 0);
            int strong = 0, healing = 0;
            for (int a = 0; a < 10; ++a) {
                strong += refpages::elementDamage(a, element, level) >= 150;
                healing += refpages::elementDamage(a, element, level) < 0;
            }
            CHECK(int(w.weak.size()) == strong && int(w.heals.size()) == healing);
        }
    const targetcard::Weakness undead4 = targetcard::weakness(9, 4);  // the concept's Wraith: fire and holy 200 %
    CHECK(undead4.weak.size() >= 2 && undead4.weak[0].second >= 200);
    CHECK(targetcard::weakness(9, 4, 1).weak.size() == 1);  // at most `most`
}

TEST(target_card_layout) {
    const targetcard::Data d = zombie();
    const targetcard::Layout L = targetcard::layout(d, texts(), 960, 10, 1.0f, false);
    CHECK(L.y == 10 && std::abs((L.x + int(L.card.x + L.card.w / 2)) - 960) <= 1);  // its middle at the screen's
    CHECK(L.card.h >= 44 && L.card.h <= 60 && L.details.w == 0);
    CHECK(inside(L.card, L.round) && inside(L.card, L.book) && L.book.x > L.element.x + L.element.w);
    CHECK(L.name.x > L.round.x + L.round.w && L.level.x > L.name.x && L.element.x > L.level.x);
    const targetcard::Layout D = targetcard::layout(d, texts(), 960, 10, 1.0f, true);
    CHECK(D.details.w > 0 && D.details.y >= D.card.y + D.card.h && D.h > L.h);
    const targetcard::Layout L2 = targetcard::layout(d, texts(), 1920, 20, 2.0f, false);
    CHECK(std::fabs(L2.card.h - 2 * L.card.h) < 1.0f && L2.y == 20);
    // the mouse: its book, the rest of it, nothing round it
    CHECK(targetcard::hitTest(L, L.book.x + L.book.w / 2, L.book.y + L.book.h / 2) == targetcard::Part::Book);
    CHECK(targetcard::hitTest(L, L.name.x + 2, L.name.y + 2) == targetcard::Part::Card);
    CHECK(targetcard::hitTest(L, L.card.x + L.card.w + 3, L.card.y + 3) == targetcard::Part::None);
    CHECK(targetcard::hitTest(D, D.details.x + 3, D.details.y + 3) == targetcard::Part::None);
}

// 3.0.25-beta.22 (RO Classic+ 4 - the owner 10.12 «1, 3,4,5,6,7,8,9»): the character's kills of it for all time after
// its level ([interface] kill_counts; -1: not shown), the card wider by them
TEST(target_card_level_says_the_kills) {
    targetcard::Data d = zombie();
    targetcard::Texts t = texts();
    t.kills = "вбито {1}";
    const std::string lv = "Lv " + std::to_string(d.level);
    CHECK_EQ(targetcard::levelText(d, t), lv);
    d.kills = 1234;
    CHECK_EQ(targetcard::levelText(d, t), lv + " \xC2\xB7 вбито " + hunt::grouped(1234));
    const targetcard::Layout with = targetcard::layout(d, t, 960, 10, 1.0f, false);
    d.kills = 0;
    CHECK_EQ(targetcard::levelText(d, t), lv + " \xC2\xB7 вбито 0");
    d.kills = -1;
    const targetcard::Layout without = targetcard::layout(d, t, 960, 10, 1.0f, false);
    CHECK(with.level.w > without.level.w && with.card.w > without.card.w);
    t.kills.clear();  // no words for them: as before
    d.kills = 5;
    CHECK_EQ(targetcard::levelText(d, t), lv);
}

// 3.0.25-beta.23 (RO Classic+ 7): a monster that can become a pet - the chance its taming item works now after its
// level and the kills ([interface] taming_chance; -1 not a pet or off), hundredths of a per cent (the server's)
TEST(target_card_level_says_the_taming_chance) {
    targetcard::Data d = zombie();
    targetcard::Texts t = texts();
    t.kills = "вбито {1}";
    t.taming = "приручення {1}";
    const std::string lv = "Lv " + std::to_string(d.level);
    d.taming = 2290;
    CHECK_EQ(targetcard::levelText(d, t), lv + " \xC2\xB7 приручення 22.9 %");
    d.kills = 7;
    CHECK_EQ(targetcard::levelText(d, t), lv + " \xC2\xB7 вбито 7 \xC2\xB7 приручення 22.9 %");
    d.taming = -1;
    CHECK_EQ(targetcard::levelText(d, t), lv + " \xC2\xB7 вбито 7");
    d.taming = 10000;
    t.taming.clear();  // no words for it: not said
    CHECK_EQ(targetcard::levelText(d, t), lv + " \xC2\xB7 вбито 7");
}

// 3.0.29-beta.77: a Storm Gust strikes ten, time and again: the card stays with the one the character fights
TEST(target_card_a_ground_skill_leaves_the_one_fought) {
    CHECK(targetcard::takesCard(false, 7, 5, true, true));   // a blow of one's own: its target the card's
    CHECK(!targetcard::takesCard(true, 7, 5, true, true));   // the storm's on another
    CHECK(targetcard::takesCard(true, 5, 5, true, true));    // on the same: the fight goes on
    CHECK(targetcard::takesCard(true, 7, 0, true, true));    // none yet
    CHECK(targetcard::takesCard(true, 7, 5, false, true));   // the card's only hits the character
    CHECK(targetcard::takesCard(true, 7, 5, true, false));   // left alone for long
}
