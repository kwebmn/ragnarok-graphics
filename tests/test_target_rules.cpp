// 3.0.27-beta.10 (#291, RO Classic+'s «Which monster comes next»; the owner 16.12 «можно», «приступай»): the rules of
// Tab and the auto-target (the walk mode's, the 3D view's, the pad's) - another player's monsters, the plants and the
// mushrooms left out, the bosses and the MVPs first - and Heal or Aid Potion on the party's most hurt in reach. Each
// its own switch, off by default.
#include <string>
#include <unordered_map>
#include <vector>

#include "core/config.hpp"
#include "core/heal_pick.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "pad/core/logic/targeting.hpp"
#include "pad_fixtures.hpp"
#include "test.hpp"

using namespace uapad;

namespace {
constexpr uint32_t kPlant = 110000001, kPoring = 110000002, kOther = 110000003, kBoss = 110000004, kMvp = 110000005;
constexpr uint32_t kStranger = 2000005, kMate = 2000006;

TargetFilter rules(bool taken, bool plants, bool bosses, const std::unordered_map<uint16_t, int>* ranks = nullptr,
                   const std::vector<uint32_t>* party = nullptr) {
    TargetFilter f;
    f.rules.skipTaken = taken;
    f.rules.skipPlants = plants;
    f.rules.bossesFirst = bosses;
    f.ranks = ranks;
    f.party = party;
    return f;
}
}  // namespace

TEST(target_rules_skip_plants_and_mushrooms) {
    WorldState w = fx::world();  // we stand at (100, 100)
    fx::addMob(w, kPlant, Cell{101, 100}, 1078);                  // Red Plant, the nearest
    fx::addMob(w, kPoring, Cell{103, 100});                       // Poring
    fx::addMob(w, kOther, Cell{102, 100}, 1182);                  // Thief Mushroom
    CHECK(targetCandidates(w, 0, {}) == (std::vector<uint32_t>{kPlant, kOther, kPoring}));  // the rules off: as before
    const TargetFilter f = rules(false, true, false);
    CHECK(targetCandidates(w, 0, {}, &f) == (std::vector<uint32_t>{kPoring}));
    CHECK(targetOrder(w, 0, {}, nullptr, &f) == (std::vector<uint32_t>{kPoring}));
    CHECK(plant(1078) && plant(1085) && plant(1182) && plant(1750));
    CHECK(!plant(1002) && !plant(1077) && !plant(1086) && !plant(1039));
}

TEST(target_rules_skip_a_monster_another_player_fights) {
    WorldState w = fx::world();
    fx::addMob(w, kPoring, Cell{102, 100});
    fx::addMob(w, kOther, Cell{104, 100});
    w.apply(EvActor{kStranger, 7, 3, 150, Cell{103, 101}, Cell{103, 101}}, 0);  // a knight, not of our party
    w.apply(EvAction{kStranger, kPoring, 0}, 1000);                              // hits the nearer one
    const TargetFilter f = rules(true, false, false);
    CHECK(targetCandidates(w, 2000, {}, &f) == (std::vector<uint32_t>{kOther}));
    CHECK(targetOrder(w, 2000, {}, nullptr, &f) == (std::vector<uint32_t>{kOther}));
    // its fight kTakenMs old: anyone's again
    CHECK(targetCandidates(w, 1000 + kTakenMs + 1, {}, &f) == (std::vector<uint32_t>{kPoring, kOther}));
    // a monster that attacks another player is that one's fight too (a player out of sight: its id an account's)
    w.apply(EvAction{kOther, 2000077, 0}, 3000);
    CHECK(targetCandidates(w, 4000, {}, &f) == (std::vector<uint32_t>{}));
    // we hit it since: our fight, not left out
    w.apply(EvAction{fx::kSelf, kPoring, 0}, 3500);
    CHECK(targetCandidates(w, 4000, {}, &f) == (std::vector<uint32_t>{kPoring}));
}

TEST(target_rules_party_fights_are_ours) {
    WorldState w = fx::world();
    fx::addMob(w, kPoring, Cell{102, 100});
    w.apply(EvActor{kMate, 4, 0, 150, Cell{103, 100}, Cell{103, 100}}, 0);  // an acolyte of our party
    w.apply(EvSkillHit{19, kMate, kPoring}, 1000);                          // its Fire Bolt on the Poring
    const std::vector<uint32_t> party{kMate};
    const TargetFilter mine = rules(true, false, false, nullptr, &party);
    CHECK(targetCandidates(w, 2000, {}, &mine) == (std::vector<uint32_t>{kPoring}));
    const TargetFilter alone = rules(true, false, false);
    CHECK(targetCandidates(w, 2000, {}, &alone).empty());
    // a homunculus' or a monster's hit is no player's (its id past the accounts')
    WorldState w2 = fx::world();
    fx::addMob(w2, kPoring, Cell{102, 100});
    w2.apply(EvAction{1100000500u, kPoring, 0}, 1000);
    CHECK(targetCandidates(w2, 2000, {}, &alone) == (std::vector<uint32_t>{kPoring}));
}

TEST(target_rules_bosses_and_mvps_first) {
    WorldState w = fx::world();
    fx::addMob(w, kPoring, Cell{101, 100});      // Poring, the nearest
    fx::addMob(w, kMvp, Cell{110, 100}, 1039);   // Baphomet, an MVP, the furthest
    fx::addMob(w, kBoss, Cell{106, 100}, 1120);  // Ghostring, a boss
    const std::unordered_map<uint16_t, int> ranks{{1039, 2}, {1120, 1}};
    const TargetFilter f = rules(false, false, true, &ranks);
    CHECK(targetCandidates(w, 0, {}, &f) == (std::vector<uint32_t>{kMvp, kBoss, kPoring}));
    CHECK(targetOrder(w, 0, {}, nullptr, &f) == (std::vector<uint32_t>{kMvp, kBoss, kPoring}));
    const TargetFilter off = rules(false, false, false, &ranks);  // the switch off: by distance
    CHECK(targetCandidates(w, 0, {}, &off) == (std::vector<uint32_t>{kPoring, kBoss, kMvp}));
}

TEST(heal_pick_the_most_hurt_in_reach) {
    using uagfx::healpick::Member;
    CHECK(uagfx::healpick::healing(28));    // Heal
    CHECK(uagfx::healpick::healing(231));   // Aid Potion (Potion Pitcher)
    CHECK(!uagfx::healpick::healing(19));   // Fire Bolt
    CHECK(!uagfx::healpick::healing(34));   // Blessing
    const std::vector<Member> party{{2000001, 90, 100, 100},   // the character
                                    {2000002, 40, 103, 100},   // 3 cells, the most hurt in reach
                                    {2000003, 10, 120, 100},   // more hurt, 20 cells: past Heal's 9
                                    {2000004, -1, 101, 100},   // not known
                                    {2000005, 0, 101, 101}};   // dead
    CHECK_EQ(uagfx::healpick::whom(party, 100, 100, 9), 2000002u);
    CHECK_EQ(uagfx::healpick::whom(party, 100, 100, 30), 2000003u);
    // the same per cent: the nearer one
    const std::vector<Member> tie{{2000001, 50, 100, 100}, {2000002, 50, 104, 100}};
    CHECK_EQ(uagfx::healpick::whom(tie, 100, 100, 9), 2000001u);
    // none hurt: none chosen (the key as before)
    const std::vector<Member> fine{{2000001, 100, 100, 100}, {2000002, 100, 101, 100}};
    CHECK_EQ(uagfx::healpick::whom(fine, 100, 100, 9), 0u);
}

// The controller: Heal from a key or a button with no one picked goes on the most hurt (the pad asks whom no more)
TEST(ctl_heal_goes_on_the_most_hurt_of_the_party) {
    using namespace fx;
    constexpr uint32_t kAcolyte = 2000002, kKnight = 2000003;
    WorldState w = slotWorld();  // F2 / Y: Heal, reach 9
    w.apply(EvActor{kAcolyte, 4, 0, 150, Cell{103, 100}, Cell{103, 100}}, 0);
    w.apply(EvActor{kKnight, 7, 0, 150, Cell{100, 104}, Cell{100, 104}}, 0);
    Controller c(Config{});
    c.setFriends({kAcolyte, kKnight});
    c.setPartyHp({{kSelf, 95}, {kAcolyte, 80}, {kKnight, 35}});
    c.setHealLowest(true);
    TickOutput o = c.tick(pad(kPadY), w, view(), 1000);
    CHECK(o.packets.size() == 1 && pid(pkt(o, 0)) == 0x0072 && rd16(pkt(o, 0).data(), 10) == 28 &&
          rd32(pkt(o, 0).data(), 21) == kKnight);
    CHECK_EQ(c.choosing(), 0u);  // no «whom?»
    // the character the most hurt: on itself
    c.tick(pad(), w, view(), 1100);
    c.setPartyHp({{kSelf, 20}, {kAcolyte, 80}, {kKnight, 35}});
    o = c.tick(pad(kPadY), w, view(), 2000);
    CHECK(o.packets.size() == 1 && rd32(pkt(o, 0).data(), 21) == kSelf);
    // the rule off: the pad asks whom, as before
    c.tick(pad(), w, view(), 2100);
    c.setHealLowest(false);
    o = c.tick(pad(kPadY), w, view(), 3000);
    CHECK(o.packets.empty());
    CHECK_EQ(c.choosing(), kAcolyte);
}

TEST(target_rules_switches_off_by_default_at_once) {
    using namespace uagfx;
    const uagfx::Config d = uagfx::parseConfig("");
    CHECK(!d.targetSkipTaken && !d.targetSkipPlants && !d.targetBossesFirst && !d.healLowest);
    const uagfx::Config on = uagfx::parseConfig("[interface]\ntarget_skip_taken = 1\ntarget_skip_plants = 1\n"
                                                "target_bosses_first = 1\nheal_lowest = 1\n");
    CHECK(on.targetSkipTaken && on.targetSkipPlants && on.targetBossesFirst && on.healLowest);
    const LiveUpdate u = liveUpdate(d, on);
    CHECK_EQ(u.applied.size(), size_t(4));
    CHECK(u.next.targetSkipTaken && u.next.targetSkipPlants && u.next.targetBossesFirst && u.next.healLowest);
    for (const char* key : {"interface.target_skip_taken", "interface.target_skip_plants",
                            "interface.target_bosses_first", "interface.heal_lowest"}) {
        CHECK(appliesNow(key));
        const settings::IniSetting* row = settings::findSetting(key);
        CHECK(row && row->page == settings::Page::Interface && row->control == settings::Control::Check);
    }
    const uagfx::Config classic = uagfx::classicLook(on);
    CHECK(!classic.targetSkipTaken && !classic.targetSkipPlants && !classic.targetBossesFirst && !classic.healLowest);
}
