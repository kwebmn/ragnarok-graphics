#include "core/stat_math.hpp"
#include "core/stat_window.hpp"
#include "test.hpp"

#include <cstdint>
#include <string>

using namespace uagfx;

// 3.0.27-beta.84 (F203, seen live 26.12: «Довідка» marked «One-Handed Sword» for a Whitesmith with a two-handed axe):
// «Характеристики» took the weapon for the first kind the server's ASPD fits. A sword's, an axe's and a two-handed
// axe's delays are the same for her class - so Adrenaline Rush counted nothing in her plan and the monsters' hits went
// by a sword's sizes. The worn weapon itself is asked now; the speed of things, a mount and passive skills is measured

namespace {

constexpr uint32_t kRight = 0x02, kLeft = 0x20, kBoth = kRight | kLeft;
constexpr int kSword = 2, kTwoHandedAxe = 7;

statwin::Data character(int job, const int (&base)[6], const int (&bonus)[6]) {
    statwin::Data d;
    for (int i = 0; i < 6; ++i) {
        d.base[i] = base[i];
        d.bonus[i] = bonus[i];
    }
    d.job = job;
    d.baseLevel = 99;
    d.jobLevel = 50;
    return d;
}

statwin::Data whitesmith() {  // the merchant of 26.12
    statwin::Data d = character(4011, {99, 97, 1, 1, 31, 1}, {15, 7, 6, 6, 11, 6});
    d.aspd = 164;
    return d;
}

int aspdOf(const statwin::Data& d, int weapon, int agi, int dex, int rate, int other = 0) {
    return statmath::aspd10(statmath::amotionRated(d.job, weapon, agi, dex, rate, other)) / 10;
}

const char* const kThen = "?";
std::string planned(const statwin::Data& d, const statwin::Plan& p, bool then) {
    statwin::Texts t;
    for (const statwin::PlanRow& r : statwin::planRows(d, p, t))
        if (r.name == "ASPD") return then ? r.then : r.now;
    return kThen;
}

}  // namespace

TEST(stat_weapon_kinds_of_the_hands) {
    using statwin::handsOf;
    using statwin::Held;
    const auto kind = [](int item, uint32_t worn) { return handsOf(Held{item, worn}, Held{}).weapon; };
    CHECK_EQ(kind(1351, kBoth), kTwoHandedAxe);
    CHECK_EQ(kind(1201, kRight), 1);
    CHECK_EQ(kind(1116, kBoth), 3);   // Katana: the game's own table says a one-handed sword, both hands hold it
    CHECK_EQ(kind(1410, kBoth), 5);   // Lance: a one-handed spear by the table
    CHECK_EQ(kind(1314, kBoth), 7);   // Tomahawk: an axe by the table
    CHECK_EQ(kind(1410, kRight), 4);
    CHECK_EQ(kind(2001, kBoth), 10);  // a two-handed staff: the server's one kind of staves
    CHECK_EQ(kind(1701, kBoth), 11);  // a bow
    CHECK_EQ(kind(28201, kBoth), -1);  // out of the game's table: not known
    CHECK_EQ(handsOf(Held{}, Held{}).weapon, 0);  // bare hands: the fist
    CHECK_EQ(handsOf(Held{}, Held{2101, kLeft}).weapon, 0);  // a shield alone
    CHECK_EQ(handsOf(Held{}, Held{1201, kLeft}).weapon, 1);  // a dagger in the left hand alone
    // an assassin's two weapons; a shield or the two-hander itself in the left hand is no second one
    const statwin::Hands two = handsOf(Held{1201, kRight}, Held{1301, kLeft});
    CHECK(two.weapon == 1 && two.other == 6);
    CHECK_EQ(handsOf(Held{1101, kRight}, Held{2101, kLeft}).other, 0);
    CHECK_EQ(handsOf(Held{1351, kBoth}, Held{1351, kBoth}).other, 0);
}

TEST(stat_weapon_the_worn_one_not_the_first_of_its_delay) {
    statwin::Data d = whitesmith();
    CHECK_EQ(statwin::weaponOf(d), kSword);  // nothing known of the hands: the first that fits, as before
    d.weapon = kTwoHandedAxe;
    CHECK_EQ(statwin::weaponOf(d), kTwoHandedAxe);
    CHECK_EQ(aspdOf(d, kTwoHandedAxe, 104, 42, 1000), d.aspd);  // the formula alone: nothing measured
    CHECK_EQ(statwin::aspdRate(d, kTwoHandedAxe, false, nullptr), 1000);
    d.weapon = 11;  // a bow: not her class's (a table's mistake) - as if not known
    CHECK_EQ(statwin::weaponOf(d), kSword);
    d.other = 7;  // nor is the second one counted with a weapon guessed
    CHECK_EQ(statwin::aspdRate(d, kSword, false, nullptr), 1000);
    d.other = 0;
    d.weapon = kTwoHandedAxe;
    d.aspd = 0;  // the ATK's kind needs no ASPD
    CHECK_EQ(statwin::weaponOf(d), kTwoHandedAxe);
    d.weapon = -1;
    CHECK_EQ(statwin::weaponOf(d), -1);
}

TEST(stat_weapon_adrenaline_rush_counts_with_the_worn_axe) {
    statwin::Data d = whitesmith();
    d.weapon = kTwoHandedAxe;
    statwin::Plan p = statwin::planFrom(d);
    CHECK(statwin::planBuffOffered(d, statwin::kBuffAdrenaline));
    CHECK_EQ(planned(d, p, true), "164,7");
    p.buffs[statwin::kBuffAdrenaline] = 1;  // cast by another blacksmith: a fifth off
    CHECK_EQ(statwin::aspdRate(d, kTwoHandedAxe, true, &p), 800);
    CHECK_EQ(planned(d, p, true), "171,8");
    d.learned[statwin::kBuffAdrenaline] = 5;  // her own: three tenths
    CHECK_EQ(planned(d, p, true), "175,3");
}

// A knight on a Peco with Cavalier Mastery 3 - a fifth slower; an ASPD card of a tenth: the server's number tells it,
// the formula with the measured part gives the server's again and the plan goes on from it
TEST(stat_weapon_speed_of_things_and_mounts_is_measured) {
    statwin::Data d = character(7, {80, 60, 40, 1, 40, 1}, {10, 5, 5, 0, 5, 0});
    d.weapon = 5;  // a two-handed spear
    for (const int others : {200, -100, -50, 500, 400, 300, 30, -30, 80, -80}) {
        const int rate = 1000 + others;
        d.aspd = aspdOf(d, 5, 65, 45, rate);
        const int got = statwin::aspdRate(d, 5, false, nullptr);
        CHECK(std::abs(got - rate) <= 15);
        CHECK_EQ(aspdOf(d, 5, 65, 45, got), d.aspd);
        statwin::Plan p = statwin::planFrom(d);
        CHECK_EQ(planned(d, p, false), std::to_string(d.aspd));
        p.base[1] = 90;  // the plan's quickness: within a point of the server's
        const int real = statmath::aspd10(statmath::amotionRated(7, 5, 95, 45, rate));
        const std::string then = planned(d, p, true);
        CHECK(std::abs(std::atoi(then.c_str()) * 10 - real) <= 15);
    }
    // with a potion on: the potion's part is the potion's, the rest measured beside it
    d.buffNow[14] = true;  // Concentration Potion: a tenth
    d.aspd = aspdOf(d, 5, 65, 45, 1000 - 100 - 100);
    CHECK(std::abs(statwin::aspdRate(d, 5, false, nullptr) - 800) <= 15);
    statwin::Plan p = statwin::planFrom(d);
    p.buffs[14] = 0;
    CHECK(std::abs(statwin::aspdRate(d, 5, true, &p) - 900) <= 15);  // without it: the things' tenth stays
    // the server's most (190) says only «at least so much»: the nearest such rate, and none with the buffs enough
    d.buffNow[14] = false;
    d.aspd = statmath::kMaxAspd;
    const int nearest = statwin::aspdRate(d, 5, false, nullptr);
    CHECK(nearest < 1000 && aspdOf(d, 5, 65, 45, nearest) == 190 && aspdOf(d, 5, 65, 45, nearest + 1) == 189);
    d.bonus[1] = 130;  // AGI 190
    CHECK_EQ(aspdOf(d, 5, 190, 45, 700), 190);
    d.buffNow[12] = true;  // Spear Quicken: three tenths
    CHECK_EQ(statwin::aspdRate(d, 5, false, nullptr), 700);
    d.bonus[1] = 180;  // AGI 240, DEX 40: the formula leaves no motion at all
    d.bonus[4] = 0;
    CHECK_EQ(statwin::aspdRate(d, 5, false, nullptr), 700);
    d.bonus[1] = 5;
    d.aspd = 0;  // not told: nothing measured
    CHECK_EQ(statwin::aspdRate(d, 5, false, nullptr), 700);
}

// Whatever the things do, the formula with the measured rate gives the server's own number back
TEST(stat_weapon_the_measured_rate_gives_the_servers_aspd_back) {
    statwin::Data d = character(7, {80, 1, 40, 1, 40, 1}, {0, 0, 0, 0, 0, 0});
    d.weapon = 5;
    int off = 0;
    for (int agi = 1; agi < 180; agi += 2)
        for (int rate = 400; rate <= 1600; rate += 7) {
            d.base[1] = agi;
            d.aspd = aspdOf(d, 5, agi, 40, rate);
            off += aspdOf(d, 5, agi, 40, statwin::aspdRate(d, 5, false, nullptr)) != d.aspd;
        }
    CHECK_EQ(off, 0);
}

// The plan's goal goes by the measured speed too: with a tenth from a card the same ASPD needs less AGI
TEST(stat_weapon_the_goal_counts_the_things) {
    statwin::Texts t;
    t.goalAspd = "{2}";
    t.goalAspdNever = "{2} забагато";
    t.goalAspdNone = "зброю не визначено";
    statwin::Data d = whitesmith();
    d.weapon = kTwoHandedAxe;
    const auto agi = [&](int goal) { return statwin::planGoals(d, statwin::planFrom(d), goal, t)[0]; };
    CHECK_EQ(agi(165), "105");
    d.base[1] = 80;  // AGI 87 in all, a card's tenth off the delay
    d.aspd = aspdOf(d, kTwoHandedAxe, 87, 42, 900);
    int need = 87, plain = 87;
    while (aspdOf(d, kTwoHandedAxe, need, 42, 900) < 166) ++need;
    while (aspdOf(d, kTwoHandedAxe, plain, 42, 1000) < 166) ++plain;
    CHECK(need > 87 && need < plain);
    CHECK_EQ(agi(166), std::to_string(need));
}

TEST(stat_weapon_two_weapons_seven_tenths_of_both) {
    statwin::Data d = character(12, {80, 80, 10, 1, 40, 1}, {5, 10, 1, 0, 5, 4});
    d.weapon = 1;
    d.other = 1;
    const int one = statmath::delayOf(12, 1), both = statmath::delayOf(12, 1, 1);
    CHECK_EQ(both, one * 2 * 7 / 10);
    CHECK_EQ(statmath::delayOf(12, 99), 0);
    CHECK_EQ(statmath::delayOf(12, 1, 99), 0);
    CHECK_EQ(statmath::delayOf(12, 99, 1), 0);
    d.aspd = aspdOf(d, 1, 90, 45, 1000, 1);
    CHECK_EQ(statwin::aspdRate(d, 1, false, nullptr), 1000);  // nothing left to measure
    const statwin::Plan p = statwin::planFrom(d);
    CHECK_EQ(planned(d, p, false), std::to_string(d.aspd));
}

TEST(stat_weapon_the_panel_tells_the_weapon_and_the_rate) {
    statwin::Texts t;
    t.howAspdWeapon = "{1} із {2}: затримка {3}";
    t.howAspdRated = "{1} із {2}: затримка {3}; бафи, речі й уміння {4} %";
    t.howAspdUnknown = "зброю не визначено";
    t.howAspdGoal = "до ASPD {1} потрібно AGI {2}";
    t.howAspdNever = "ASPD {1}: AGI {2} забагато";
    t.howHits = "{1} на секунду";
    statwin::Data d = whitesmith();
    d.weapon = kTwoHandedAxe;
    const auto panel = [&] { return statwin::explained(d, statwin::kBattle + 7, t).lines; };
    CHECK_EQ(panel()[0], "Whitesmith із Two-Handed Axe: затримка 650");
    CHECK(panel()[1].find("= 297 → 353 · ASPD = 200 − 353/10 = 164,7") != std::string::npos);
    // Adrenaline Rush on: the rate in the sum, the goal by it too
    d.buffNow[statwin::kBuffAdrenaline] = true;
    d.aspd = 171;
    CHECK_EQ(panel()[0], "Whitesmith із Two-Handed Axe: затримка 650; бафи, речі й уміння −20 %");
    CHECK(panel()[1].find("= 297 → 353 × 80 % = 282 · ASPD = 200 − 282/10 = 171,8") != std::string::npos);
    CHECK_EQ(panel()[3], "до ASPD 172 потрібно AGI 105");
    // slower than the formula (a mount): a plus
    d.buffNow[statwin::kBuffAdrenaline] = false;
    d.aspd = aspdOf(d, kTwoHandedAxe, 104, 42, 1200);
    CHECK_EQ(panel()[0], "Whitesmith із Two-Handed Axe: затримка 650; бафи, речі й уміння +20 %");
    // the server's most: no next one to reach
    d.aspd = statmath::kMaxAspd;
    CHECK_EQ(panel().size(), size_t(3));
    // two weapons named both
    statwin::Data a = character(12, {80, 80, 10, 1, 40, 1}, {5, 10, 1, 0, 5, 4});
    a.weapon = 1;
    a.other = 1;
    a.aspd = aspdOf(a, 1, 90, 45, 1000, 1);
    const std::string two = statwin::explained(a, statwin::kBattle + 7, t).lines[0];
    CHECK_EQ(two, "Assassin із Dagger + Dagger: затримка " + std::to_string(statmath::delayOf(12, 1, 1)));
}
