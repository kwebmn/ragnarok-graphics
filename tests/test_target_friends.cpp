// 3.0.27-beta.11 (RO Classic+ idea 10, «ещё правила цели»; the owner 16.12 «можно сделать все»): the walk mode's own
// key for the friends (G by default, [keys] friend): you, then the party in sight, then the players near, then none
// again - a support skill from a key goes on the one chosen with no click; [interface] target_skip_passive - Tab and
// the auto-target leave out the monsters that do not attack first unless they fight us; [interface] target_after_kill
// - the target killed: the nearest monster no other player fights chosen (not attacked). Each off by default; Ctrl+Tab
// stays the minimap's (the game's own key).
#include <unordered_set>
#include <vector>

#include "core/config.hpp"
#include "core/key_binds.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "pad/core/logic/controller.hpp"
#include "pad/core/logic/targeting.hpp"
#include "pad_fixtures.hpp"
#include "test.hpp"

using namespace uapad;

namespace {
constexpr uint32_t kMate = 2000002, kKnight = 2000003, kFar = 2000004, kHidden = 2000005;
constexpr uint32_t kPoring = 110000002, kHornet = 110000003, kFabre = 110000004;
}  // namespace

TEST(ctl_friend_key_you_party_players_none) {
    using namespace fx;
    WorldState w = slotWorld();
    w.apply(EvActor{kMate, 4, 0, 150, Cell{104, 100}, Cell{104, 100}}, 0);     // an acolyte of our party
    w.apply(EvActor{kKnight, 7, 0, 150, Cell{101, 100}, Cell{101, 100}}, 0);   // a knight, nearer, not ours
    w.apply(EvActor{kFar, 7, 0, 150, Cell{140, 100}, Cell{140, 100}}, 0);      // past the reach
    w.apply(EvActor{kHidden, 12, 0, 150, Cell{102, 100}, Cell{102, 100}}, 0);  // an assassin cloaked
    w.apply(EvActorOption{kHidden, 0, 0, 0x04}, 0);
    addMob(w, kPoring, Cell{103, 100});
    Controller c(Config{});
    c.setFriends({kMate});
    CHECK_EQ(c.friendTarget(), 0u);
    uint32_t t = 1000;
    const auto press = [&](int dir) {
        c.keyFriend(dir);
        c.tick(pad(), w, view(), t += 100);
        return c.friendTarget();
    };
    CHECK_EQ(press(1), kSelf);   // you first
    CHECK_EQ(press(1), kMate);   // the party
    CHECK_EQ(press(1), kKnight);  // the players near
    CHECK_EQ(press(1), 0u);      // none: as before
    CHECK_EQ(press(-1), kKnight);  // back from none: the last
    CHECK_EQ(c.target(), 0u);      // the monsters' target its own
}

TEST(ctl_support_skill_from_a_key_on_the_friend) {
    using namespace fx;
    WorldState w = slotWorld();  // F2: Heal, reach 9; F7: Fire Bolt
    w.apply(EvActor{kMate, 4, 0, 150, Cell{104, 100}, Cell{104, 100}}, 0);
    addMob(w, kPoring, Cell{103, 100});
    Controller c(Config{});
    c.setFriends({kMate});
    c.keyFriend(1);
    c.tick(pad(), w, view(), 1000);
    c.keyFriend(1);
    c.tick(pad(), w, view(), 1100);
    CHECK_EQ(c.friendTarget(), kMate);
    c.keyAction(Action{Action::Kind::Slot, 1});  // F2 Heal by a key
    TickOutput o = c.tick(pad(), w, view(), 1200);
    CHECK(o.packets.size() == 1 && pid(pkt(o, 0)) == 0x0072 && rd16(pkt(o, 0).data(), 10) == 28 &&
          rd32(pkt(o, 0).data(), 21) == kMate);
    CHECK_EQ(c.choosing(), 0u);  // no «whom?»
    // a fighting skill stays the monsters': not on the friend
    c.keyCycle(1);
    c.tick(pad(), w, view(), 1300);
    c.keyAction(Action{Action::Kind::Slot, 6});  // F7 Fire Bolt
    o = c.tick(pad(), w, view(), 1400);
    CHECK(o.packets.size() == 1 && rd16(pkt(o, 0).data(), 10) == 19 && rd32(pkt(o, 0).data(), 21) == kPoring);
    // the friend gone from sight: none
    w.apply(EvVanish{kMate, 0}, 1500);
    c.tick(pad(), w, view(), 1600);
    CHECK_EQ(c.friendTarget(), 0u);
}

TEST(target_rules_skip_passive_monsters) {
    WorldState w = fx::world();
    fx::addMob(w, kPoring, Cell{101, 100});         // Poring: passive, the nearest
    fx::addMob(w, kHornet, Cell{103, 100}, 1004);   // Hornet: aggressive
    fx::addMob(w, kFabre, Cell{102, 100}, 1007);    // Fabre: passive
    const std::unordered_set<uint16_t> passive{1002, 1007};
    TargetFilter f;
    f.rules.skipPassive = true;
    f.passive = &passive;
    CHECK(f.rules.any());
    CHECK(targetCandidates(w, 1000, {}, &f) == (std::vector<uint32_t>{kHornet}));
    CHECK(targetOrder(w, 1000, {}, nullptr, &f) == (std::vector<uint32_t>{kHornet}));
    // one fighting us, or one we hit: a target again
    w.apply(EvAction{kFabre, fx::kSelf, 0}, 1500);
    w.apply(EvAction{fx::kSelf, kPoring, 0}, 1600);
    CHECK(targetCandidates(w, 2000, {}, &f) == (std::vector<uint32_t>{kPoring, kFabre, kHornet}));
    // no table (the reference not loaded): none left out
    TargetFilter bare;
    bare.rules.skipPassive = true;
    WorldState w2 = fx::world();
    fx::addMob(w2, kPoring, Cell{101, 100});
    CHECK(targetCandidates(w2, 1000, {}, &bare) == (std::vector<uint32_t>{kPoring}));
}

TEST(ctl_target_after_kill_the_nearest_free_one) {
    using namespace fx;
    constexpr uint32_t kStranger = 2000009, kSpare = 110000005;
    const auto make = [&]() {
        WorldState w = world();
        addMob(w, kPoring, Cell{101, 100});
        addMob(w, kHornet, Cell{104, 100}, 1004);
        addMob(w, kFabre, Cell{102, 101}, 1007);
        addMob(w, kSpare, Cell{106, 100}, 1004);  // free, further
        w.apply(EvActor{kStranger, 7, 0, 150, Cell{103, 102}, Cell{103, 102}}, 0);
        w.apply(EvAction{kStranger, kFabre, 0}, 500);  // another player's fight
        return w;
    };
    WorldState w = make();
    Controller c(Config{});
    TargetRules r;
    r.afterKill = true;
    c.setTargetRules(r);
    c.keyCycle(1);
    c.tick(pad(), w, view(), 1000);
    CHECK_EQ(c.target(), kPoring);
    w.apply(EvVanish{kPoring, 1}, 1100);  // killed
    TickOutput o = c.tick(pad(), w, view(), 1200);
    CHECK_EQ(c.target(), kHornet);  // the Fabre is another player's
    CHECK(o.packets.empty());       // chosen, not attacked
    w.apply(EvVanish{kHornet, 0}, 1300);  // out of sight, not killed: none chosen (the spare one not taken)
    c.tick(pad(), w, view(), 1400);
    CHECK_EQ(c.target(), 0u);
    // the rule off: none after a kill, as before
    WorldState w2 = make();
    Controller off(Config{});
    off.keyCycle(1);
    off.tick(pad(), w2, view(), 1000);
    w2.apply(EvVanish{kPoring, 1}, 1100);
    off.tick(pad(), w2, view(), 1200);
    CHECK_EQ(off.target(), 0u);
}

TEST(target_friends_switches_and_key) {
    using namespace uagfx;
    const uagfx::Config d = uagfx::parseConfig("");
    CHECK(!d.targetSkipPassive && !d.targetAfterKill);
    const uagfx::Config on = uagfx::parseConfig("[interface]\ntarget_skip_passive = 1\ntarget_after_kill = 1\n");
    CHECK(on.targetSkipPassive && on.targetAfterKill);
    const LiveUpdate u = liveUpdate(d, on);
    CHECK_EQ(u.applied.size(), size_t(2));
    for (const char* key : {"interface.target_skip_passive", "interface.target_after_kill"}) {
        CHECK(appliesNow(key));
        const settings::IniSetting* row = settings::findSetting(key);
        CHECK(row && row->page == settings::Page::Interface && row->control == settings::Control::Check);
    }
    const uagfx::Config classic = classicLook(on);
    CHECK(!classic.targetSkipPassive && !classic.targetAfterKill);
    // the walk mode's friends key: G by default, its own [keys] line
    const keybinds::Binds b = keybinds::defaults();
    CHECK_EQ(b.scan[int(keybinds::Bind::Friend)], 0x22u);  // G
    CHECK_EQ(std::string(keybinds::settingKey(keybinds::Bind::Friend)), std::string("friend"));
    CHECK(settings::findSetting("keys.friend") != nullptr);
}
