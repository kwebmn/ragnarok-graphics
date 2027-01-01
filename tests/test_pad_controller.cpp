#include <cmath>

#include "pad/core/config/bindings.hpp"
#include "pad/core/logic/npc_hint.hpp"
#include "pad_fixtures.hpp"
#include "test.hpp"

using namespace fx;

namespace {

constexpr double kPi = 3.14159265358979323846;

}  // namespace

// --- walking ---

TEST(ctl_walk_ring_point_and_stop) {
    Controller c(Config{});
    WorldState w = world();
    PadState p = pad();
    p.lx = 1.0f;  // full right
    TickOutput o = c.tick(p, w, view(), 100);
    CHECK(o.mouse.active && o.mouse.lmb);
    CHECK_EQ(o.mouse.x, 532);  // centre (400, 300) + 0.22 * 600 = 132 px
    CHECK_EQ(o.mouse.y, 300);
    p.lx = 0;
    p.ly = 1.0f;  // stick up -> screen up
    o = c.tick(p, w, view(), 150);
    CHECK_EQ(o.mouse.x, 400);
    CHECK_EQ(o.mouse.y, 168);
    o = c.tick(pad(), w, view(), 200);  // released
    CHECK(!o.mouse.active);
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x00a7);
    CHECK(decodePos3(pkt(o, 0).data(), 5) == (Cell{100, 100}));
}

// --- 3.0.11-beta.88: walking without the mouse (the concept «Контроллер в интерфейсе uaRO», stage 4) ---

TEST(ctl_direct_walk_along_the_stick) {
    Controller c(Config{});
    c.setDirectWalk(true);
    c.setLook(0, 1);  // the camera looks north: the stick's up is north, its right east
    WorldState w = world();
    PadState p = pad();
    p.lx = 1.0f;
    TickOutput o = c.tick(p, w, view(), 100);
    CHECK(!o.mouse.active);  // the mouse is left alone
    // 3.0.20-beta.58 (the owner: «когда я нажимаю один раз то он сильно далеко отбегает»): a tap's reach first - a
    // cell; held, a cell more every 100 ms (two thirds of a cell's walk at the game's 150 ms a cell)
    CHECK(o.packets.size() == 1 && pid(pkt(o, 0)) == 0x00a7 && decodePos3(pkt(o, 0).data(), 5) == (Cell{101, 100}));
    CHECK(c.walkTarget() && *c.walkTarget() == (Cell{101, 100}));
    o = c.tick(p, w, view(), 150);  // within the tap: nothing more
    CHECK(o.packets.empty());
    o = c.tick(p, w, view(), 200);  // held on: two cells - before the character gets to the first
    CHECK(o.packets.size() == 1 && decodePos3(pkt(o, 0).data(), 5) == (Cell{102, 100}));
    // 3.0.11-beta.102: held, 5 cells ahead at the game's speed, the same at any zoom; the game's own cell halfway
    // there - asked on before it arrives and stands
    c.setSelfCell(Cell{103, 100});
    o = c.tick(p, w, view(), 700);
    CHECK(o.packets.size() == 1 && decodePos3(pkt(o, 0).data(), 5) == (Cell{108, 100}));
    p.lx = 0;
    p.ly = 1.0f;  // up: north - another way at once
    o = c.tick(p, w, view(), 820);
    CHECK(o.packets.size() == 1 && decodePos3(pkt(o, 0).data(), 5) == (Cell{103, 105}));
    o = c.tick(pad(), w, view(), 1000);  // let go: the cell it steps into, no further
    CHECK(o.packets.size() == 1 && pid(pkt(o, 0)) == 0x00a7 && decodePos3(pkt(o, 0).data(), 5) == (Cell{103, 101}));
    CHECK(!c.walkTarget());
}

// 3.0.18-beta.207 (the keyboard concept, stage 1): the arrows walk as the stick does without the mouse - whatever
// [interface] pad_walk says and with the pad switched off; let go, the character stands at the next cell
TEST(ctl_keys_walk_without_the_mouse_mode) {
    Controller c(Config{});  // the pad's own walk holds the mouse (pad_walk mouse): the keys still walk without it
    c.setLook(0, 1);
    WorldState w = world();
    PadState p = pad();
    p.lx = 1.0f;
    p.keyWalk = true;
    TickOutput o = c.tick(p, w, view(), 100);
    CHECK(!o.mouse.active);
    // (3.0.20-beta.58: a tap's reach first - a cell)
    CHECK(o.packets.size() == 1 && pid(pkt(o, 0)) == 0x00a7 && decodePos3(pkt(o, 0).data(), 5) == (Cell{101, 100}));
    o = c.tick(p, w, view(), 700);  // the arrow held: the whole lead
    CHECK(o.packets.size() == 1 && decodePos3(pkt(o, 0).data(), 5) == (Cell{105, 100}));
}

TEST(ctl_keys_walk_with_the_pad_off) {
    Controller c(Config{});
    c.setLook(0, 1);
    WorldState w = world();
    c.tick(pad(kPadBack), w, view(), 50);  // Back: the pad off
    CHECK(!c.enabled());
    PadState p = pad();
    p.ly = 1.0f;
    p.keyWalk = true;
    TickOutput o = c.tick(p, w, view(), 100);
    CHECK(o.packets.size() == 1 && decodePos3(pkt(o, 0).data(), 5) == (Cell{100, 101}));  // a tap's reach
    o = c.tick(p, w, view(), 700);
    CHECK(o.packets.size() == 1 && decodePos3(pkt(o, 0).data(), 5) == (Cell{100, 105}));  // held
}

// 3.0.29-beta.67: held through a portal the walk begins anew on the other side: asked for at once, a cell first - not
// a second later by the cell of the map left; let go as one comes out - no step at all
TEST(ctl_walk_held_through_a_portal) {
    Controller c(Config{});
    c.setLook(0, 1);
    WorldState w = world();
    PadState p = pad();
    p.ly = 1.0f;
    p.keyWalk = true;
    c.tick(p, w, view(), 100);
    c.tick(p, w, view(), 700);
    w.apply(EvMapChange{"alberta_in", Cell{180, 30}}, 800);
    c.onMapLoaded();
    c.setLook(0, -1);  // out of it the camera looks the other way
    TickOutput o = c.tick(p, w, view(), 810);
    CHECK(o.packets.size() == 1 && decodePos3(pkt(o, 0).data(), 5) == (Cell{180, 29}));
    o = c.tick(p, w, view(), 1500);
    CHECK(o.packets.size() == 1 && decodePos3(pkt(o, 0).data(), 5) == (Cell{180, 25}));
    w.apply(EvMapChange{"alberta", Cell{117, 34}}, 1600);
    c.onMapLoaded();
    PadState let = pad();
    let.keyWalk = true;
    o = c.tick(let, w, view(), 1610);
    CHECK(o.packets.empty());
}

TEST(ctl_keys_let_go_stops) {
    Controller c(Config{});
    c.setLook(0, 1);
    WorldState w = world();
    PadState p = pad();
    p.lx = 1.0f;
    p.keyWalk = true;
    c.tick(p, w, view(), 100);
    PadState let = pad();  // the arrows let go: the keys still the input for this tick
    let.keyWalk = true;
    TickOutput o = c.tick(let, w, view(), 300);
    CHECK(o.packets.size() == 1 && pid(pkt(o, 0)) == 0x00a7 && decodePos3(pkt(o, 0).data(), 5) == (Cell{101, 100}));
    CHECK(!c.walkTarget());
}

TEST(ctl_direct_walk_turns_with_the_camera) {
    Controller c(Config{});
    c.setDirectWalk(true);
    c.setLook(1, 0);  // the camera looks east: the stick's up is east, its right south
    WorldState w = world();
    PadState p = pad();
    p.ly = 1.0f;
    TickOutput o = c.tick(p, w, view(), 100);
    CHECK(!o.packets.empty() && decodePos3(pkt(o, 0).data(), 5) == (Cell{101, 100}));  // (a tap's reach)
    o = c.tick(p, w, view(), 700);
    CHECK(!o.packets.empty() && decodePos3(pkt(o, 0).data(), 5) == (Cell{105, 100}));
    p.ly = 0;
    p.lx = 1.0f;
    o = c.tick(p, w, view(), 900);
    CHECK(!o.packets.empty() && decodePos3(pkt(o, 0).data(), 5) == (Cell{100, 95}));
}

TEST(ctl_direct_walk_stops_short_of_a_wall_and_goes_round_a_post) {
    Controller c(Config{});
    c.setDirectWalk(true);
    c.setLook(0, 1);
    GroundGrid g;
    g.w = g.h = 200;
    g.walk.assign(200 * 200, 1);
    for (int y = 0; y < 200; ++y) g.walk[size_t(y) * 200 + 104] = 0;  // a wall at x 104
    c.setGround(&g);
    WorldState w = world();
    PadState p = pad();
    p.lx = 1.0f;
    TickOutput o = c.tick(p, w, view(), 100);
    CHECK(!o.packets.empty() && decodePos3(pkt(o, 0).data(), 5) == (Cell{101, 100}));  // (a tap's reach)
    o = c.tick(p, w, view(), 700);  // held: the whole lead, short of the wall
    CHECK(!o.packets.empty() && decodePos3(pkt(o, 0).data(), 5) == (Cell{103, 100}));
    g.walk[size_t(100) * 200 + 101] = 0;  // a post right in front: round it, short of the wall
    o = c.tick(p, w, view(), 1100);
    CHECK(o.packets.size() == 1 && decodePos3(pkt(o, 0).data(), 5) == (Cell{103, 103}));
    CHECK(c.walkTarget() && *c.walkTarget() == (Cell{103, 103}));
    for (int x = 99; x <= 101; ++x)  // boxed in: nowhere to go, nothing asked
        for (int y = 99; y <= 101; ++y)
            if (x != 100 || y != 100) g.walk[size_t(y) * 200 + size_t(x)] = 0;
    o = c.tick(p, w, view(), 2300);
    CHECK(o.packets.empty() && c.walkTarget() && *c.walkTarget() == (Cell{100, 100}));
}

// 3.0.11-beta.103: the arrow's way and its wall - the stick's way on the ground (east, north), whether a wall cuts the
// cell asked for short of the lead (a red bar across the arrow's end); nothing after letting go
TEST(ctl_direct_walk_tells_the_arrow_its_way_and_a_wall) {
    Controller c(Config{});
    c.setDirectWalk(true);
    c.setLook(0, 1);
    GroundGrid g;
    g.w = g.h = 200;
    g.walk.assign(200 * 200, 1);
    for (int y = 0; y < 200; ++y) g.walk[size_t(y) * 200 + 104] = 0;  // a wall at x 104
    c.setGround(&g);
    WorldState w = world();
    PadState p = pad();
    p.lx = 1.0f;
    c.tick(p, w, view(), 100);
    // (3.0.20-beta.58: a tap's reach is a cell - the wall four cells off is not in its way yet)
    CHECK(std::fabs(c.walkWay().east - 1) < 1e-9 && std::fabs(c.walkWay().north) < 1e-9 && !c.walkCut());
    c.tick(p, w, view(), 700);  // held: the whole lead meets the wall
    CHECK(c.walkCut());
    p.lx = 0;
    p.ly = 1.0f;
    c.tick(p, w, view(), 900);
    CHECK(std::fabs(c.walkWay().north - 1) < 1e-9 && !c.walkCut());  // north: open ground
    p.ly = 0;
    p.lx = 1.0f;
    c.tick(p, w, view(), 1100);
    CHECK(c.walkCut());
    c.tick(pad(), w, view(), 1300);  // let go
    CHECK(!c.walkCut());
}

// 3.0.11-beta.104: the arrow lies along the way the character walks - a slide's along a post, not into it - and is as
// long as the lead (cells by the speed)
TEST(ctl_direct_walk_tells_the_way_it_marches_and_the_lead) {
    Controller c(Config{});
    c.setDirectWalk(true);
    c.setLook(0, 1);
    GroundGrid g;
    g.w = g.h = 200;
    g.walk.assign(200 * 200, 1);
    g.walk[size_t(100) * 200 + 101] = 0;  // a post right in front
    c.setGround(&g);
    WorldState w = world();
    PadState p = pad();
    p.lx = 1.0f;
    c.tick(p, w, view(), 100);
    const double d = std::sqrt(0.5);
    CHECK(std::fabs(c.walkWay().east - d) < 1e-6 && std::fabs(std::fabs(c.walkWay().north) - d) < 1e-6);
    CHECK_EQ(c.walkLead(), 1);  // 3.0.20-beta.58: a tap's reach
    c.tick(p, w, view(), 700);
    CHECK_EQ(c.walkLead(), 5);  // held: the lead by the speed
    g.walk[size_t(100) * 200 + 101] = 1;  // gone: straight on again
    c.tick(p, w, view(), 900);
    CHECK(std::fabs(c.walkWay().east - 1) < 1e-9);
}

TEST(ctl_walk_radius_changes_at_once) {
    Controller c(Config{});
    WorldState w = world();
    PadState right = pad();
    right.lx = 1.0f;
    TickOutput o = c.tick(right, w, view(), 1000);  // 800x600: 22% of 600 = 132 px right of the centre
    CHECK_EQ(o.mouse.x, 400 + 132);
    c.setWalkRadius(0.10f);
    o = c.tick(right, w, view(), 1100);
    CHECK_EQ(o.mouse.x, 400 + 60);
}

TEST(ctl_walk_stop_note_tells_where) {
    Controller c(Config{});
    WorldState w = world();
    PadState p = pad();
    p.lx = 1.0f;
    c.tick(p, w, view(), 100);
    CHECK(c.walking());
    w.apply(EvSelfWalk{Cell{100, 100}, Cell{108, 100}}, 120);  // the server walks us east
    TickOutput o = c.tick(pad(), w, view(), 450);              // released: 2 cells walked by now
    CHECK(!c.walking());
    bool found = false;
    for (const std::string& n : o.notes)
        found = found || n == "walk stop at (104,100): we are at about (102,100), heading for (108,100)";
    CHECK(found);
}

TEST(ctl_walk_stop_goes_two_cells_ahead) {
    Controller c(Config{});
    WorldState w = world();
    PadState p = pad();
    p.lx = 1.0f;
    c.tick(p, w, view(), 100);
    c.onClientWalk(Cell{108, 100}, w, 110);  // the client asks for the cell under the walking point
    w.apply(EvSelfWalk{Cell{100, 100}, Cell{108, 100}}, 120);
    TickOutput o = c.tick(pad(), w, view(), 450);  // released: we think we are at (102,100)
    CHECK_EQ(o.packets.size(), 1u);
    CHECK(decodePos3(pkt(o, 0).data(), 5) == (Cell{104, 100}));  // the server is a step or two on already
}

TEST(ctl_walk_stop_not_past_the_destination) {
    Controller c(Config{});
    WorldState w = world();
    PadState p = pad();
    p.lx = 1.0f;
    c.tick(p, w, view(), 100);
    c.onClientWalk(Cell{101, 100}, w, 110);
    w.apply(EvSelfWalk{Cell{100, 100}, Cell{101, 100}}, 120);
    TickOutput o = c.tick(pad(), w, view(), 140);
    CHECK(decodePos3(pkt(o, 0).data(), 5) == (Cell{101, 100}));
}

TEST(ctl_quick_tap_stops_two_cells_out) {
    Controller c(Config{});
    WorldState w = world();
    PadState p = pad();
    p.lx = 1.0f;
    c.tick(p, w, view(), 100);
    c.onClientWalk(Cell{108, 100}, w, 110);  // asked for, but the server has not answered yet
    TickOutput o = c.tick(pad(), w, view(), 150);
    CHECK(decodePos3(pkt(o, 0).data(), 5) == (Cell{102, 100}));
}

TEST(ctl_walk_deadzone_and_center_press) {
    Config cfg;
    cfg.press = PressMode::Center;
    Controller c(cfg);
    WorldState w = world();
    PadState p = pad();
    p.lx = 0.2f;  // inside the 0.25 dead zone
    CHECK(!c.tick(p, w, view(), 10).mouse.active);
    p.lx = -1.0f;
    TickOutput o = c.tick(p, w, view(), 20);
    CHECK(o.mouse.active && o.mouse.lmb);
    CHECK_EQ(o.mouse.x, 400);  // the first frame presses at the centre
    CHECK_EQ(o.mouse.y, 300);
    o = c.tick(p, w, view(), 30);
    CHECK_EQ(o.mouse.x, 268);
    CHECK_EQ(o.mouse.y, 300);
}

TEST(ctl_inactive_when_unfocused_disabled_or_disconnected) {
    Controller c(Config{});
    WorldState w = world();
    PadState p = pad();
    p.lx = 1.0f;
    ViewInfo unfocused = view();
    unfocused.focused = false;
    CHECK(!c.tick(p, w, unfocused, 10).mouse.active);
    PadState off = p;
    off.connected = false;
    CHECK(!c.tick(off, w, view(), 20).mouse.active);
    TickOutput o = c.tick(pad(kPadBack), w, view(), 30);
    CHECK(!c.enabled());
    CHECK(o.rumble == Rumble::PadOff);
    CHECK(!c.tick(p, w, view(), 40).mouse.active);
    o = c.tick(pad(kPadBack), w, view(), 50);
    CHECK(c.enabled());
    CHECK(o.rumble == Rumble::PadOn);
    Config cfg;
    cfg.enabled = false;
    Controller startsOff(cfg);
    CHECK(!startsOff.enabled());
}

TEST(ctl_nothing_happens_while_dead_or_before_login) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 100});
    w.apply(EvVanish{kSelf, 1}, 0);
    PadState p = pad(kPadA);
    p.lx = 1.0f;
    TickOutput o = c.tick(p, w, view(), 1000);
    CHECK(!o.mouse.active);
    CHECK(o.packets.empty());
    WorldState notYet;
    notYet.reset(kSelf);
    CHECK(!c.tick(p, notYet, view(), 1100).mouse.active);
}

TEST(ctl_buttons_held_before_focus_returns_do_nothing) {
    Controller c(Config{});
    WorldState w = slotWorld();
    addMob(w, 110000001, Cell{101, 100});
    ViewInfo unfocused = view();
    unfocused.focused = false;
    c.tick(pad(kPadA | kPadY), w, unfocused, 1000);  // pressed while the game window was in the background
    TickOutput o = c.tick(pad(kPadA | kPadY), w, view(), 1100);
    CHECK(o.packets.empty());
    CHECK_EQ(c.target(), 0u);
    o = c.tick(pad(kPadA | kPadY), w, view(), 2000);  // no repeat and no held attack either
    CHECK(o.packets.empty());
    CHECK_EQ(c.target(), 0u);
}

// --- A: attack ---

TEST(ctl_attack_takes_nearest_and_marks_it) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000003, Cell{106, 100});  // distance 6
    addMob(w, 110000001, Cell{102, 101});  // distance 2
    TickOutput o = c.tick(pad(kPadA), w, view(), 1000);
    CHECK_EQ(c.target(), 110000001u);
    CHECK(c.attacking());
    CHECK(o.rumble == Rumble::TargetSwitch);
    CHECK_EQ(o.mark, 110000001u);
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x0190);
    CHECK_EQ(rd32(pkt(o, 0).data(), 5), 110000001u);
    CHECK_EQ(pkt(o, 0)[18], 7);
    o = c.tick(pad(), w, view(), 1100);  // released: the server keeps attacking on its own
    CHECK(o.packets.empty());
    CHECK_EQ(o.mark, 0u);
}

// 3.0.18-beta.209 (the keyboard concept, stage 3): the keys' actions - fired as the pad's buttons' once, with the pad
// off too; Tab's next target nearest first, round again
TEST(ctl_key_attack_fires_as_a_button) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 101});
    c.keyAction(Action{Action::Kind::Attack});
    PadState p = pad();
    p.keyActs = true;
    TickOutput o = c.tick(p, w, view(), 1000);
    CHECK_EQ(c.target(), 110000001u);
    CHECK(o.packets.size() == 1 && pid(pkt(o, 0)) == 0x0190);
    o = c.tick(pad(), w, view(), 1100);  // once: nothing asked again
    CHECK(o.packets.empty());
}

TEST(ctl_key_actions_with_the_pad_off) {
    Controller c(Config{});
    WorldState w = world();
    c.tick(pad(kPadBack), w, view(), 50);
    CHECK(!c.enabled());
    addMob(w, 110000001, Cell{102, 101});
    c.keyAction(Action{Action::Kind::Attack});
    PadState p = pad();
    p.keyActs = true;
    TickOutput o = c.tick(p, w, view(), 1000);
    CHECK(o.packets.size() == 1 && pid(pkt(o, 0)) == 0x0190);
}

// the final review: a key's action pressed while an NPC window is open is dropped - not fired when the window closes
TEST(ctl_key_action_dropped_in_an_npc_window) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 101});
    c.keyAction(Action{Action::Kind::Attack});
    PadState p = pad();
    p.keyActs = true;
    ViewInfo talking = view();
    talking.dialog = NpcDialog::Next;
    TickOutput o = c.tick(p, w, talking, 1000);
    CHECK(o.packets.empty());
    o = c.tick(pad(), w, view(), 1100);  // the window closed: nothing fired late
    CHECK(o.packets.empty());
}

TEST(ctl_key_cycle_target_nearest_first) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000003, Cell{106, 100});  // distance 6
    addMob(w, 110000001, Cell{102, 101});  // distance 2
    PadState p = pad();
    p.keyActs = true;
    c.keyCycle(1);
    TickOutput o = c.tick(p, w, view(), 1000);
    CHECK_EQ(c.target(), 110000001u);
    CHECK_EQ(o.mark, 110000001u);
    CHECK(o.packets.empty());  // chosen, not attacked
    c.keyCycle(1);
    c.tick(p, w, view(), 1100);
    CHECK_EQ(c.target(), 110000003u);
    c.keyCycle(1);
    c.tick(p, w, view(), 1200);
    CHECK_EQ(c.target(), 110000001u);  // round again
    c.keyCycle(-1);
    c.tick(p, w, view(), 1300);
    CHECK_EQ(c.target(), 110000003u);
}

TEST(ctl_attack_tap_stops_when_target_dies) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 100});
    addMob(w, 110000002, Cell{104, 100});
    c.tick(pad(kPadA), w, view(), 1000);
    c.tick(pad(), w, view(), 1100);
    w.apply(EvVanish{110000001, 1}, 1200);
    TickOutput o = c.tick(pad(), w, view(), 1300);
    CHECK_EQ(c.target(), 0u);
    CHECK(!c.attacking());
    CHECK(o.packets.empty());
    CHECK(c.tick(pad(), w, view(), 2000).packets.empty());  // the next one is not taken
}

TEST(ctl_held_attack_moves_on_to_next) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 100});
    addMob(w, 110000002, Cell{104, 100});
    c.tick(pad(kPadA), w, view(), 1000);
    c.tick(pad(kPadA), w, view(), 1100);
    w.apply(EvVanish{110000001, 1}, 1200);
    TickOutput o = c.tick(pad(kPadA), w, view(), 1400);
    CHECK_EQ(c.target(), 110000002u);
    CHECK_EQ(o.mark, 110000002u);
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x0190);
    CHECK_EQ(rd32(pkt(o, 0).data(), 5), 110000002u);
}

TEST(ctl_target_further_than_24_cells_is_dropped) {  // 3.0.11-beta.253: was 15 (a fought one: kKeepReach)
    Controller c(Config{});
    WorldState w = world();  // we stand at (100, 100)
    addMob(w, 110000001, Cell{102, 100});
    c.tick(pad(kPadA), w, view(), 1000);
    c.tick(pad(), w, view(), 1100);
    w.apply(EvSetPos{110000001, Cell{109, 100}}, 1200);  // 9 cells: a hunter shooting from afar keeps it
    c.tick(pad(), w, view(), 1300);
    CHECK_EQ(c.target(), 110000001u);
    w.apply(EvSetPos{110000001, Cell{116, 100}}, 1400);  // 16 cells: kept now
    c.tick(pad(), w, view(), 1450);
    CHECK_EQ(c.target(), 110000001u);
    w.apply(EvSetPos{110000001, Cell{125, 100}}, 1460);  // 25 cells
    TickOutput o = c.tick(pad(), w, view(), 1500);
    CHECK_EQ(c.target(), 0u);
    CHECK(!c.attacking());
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x0118);  // the server may be chasing it: stop that too
    bool noted = false;
    for (const std::string& n : o.notes) noted = noted || n.find("too far") != std::string::npos;
    CHECK(noted);
}

TEST(ctl_held_attack_leaves_a_far_target_for_the_nearest) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 100});
    addMob(w, 110000002, Cell{97, 100});
    c.tick(pad(kPadA), w, view(), 1000);
    CHECK_EQ(c.target(), 110000001u);
    w.apply(EvSetPos{110000001, Cell{120, 100}}, 1100);  // 3.0.11-beta.253: 20 cells - a fought one still kept
    c.tick(pad(kPadA), w, view(), 1250);
    CHECK_EQ(c.target(), 110000001u);
    w.apply(EvSetPos{110000001, Cell{126, 100}}, 1300);  // past kKeepReach: left for the nearest
    TickOutput o = c.tick(pad(kPadA), w, view(), 1400);
    CHECK_EQ(c.target(), 110000002u);
    CHECK_EQ(o.packets.size(), 2u);
    CHECK_EQ(pid(pkt(o, 0)), 0x0118);
    CHECK_EQ(pid(pkt(o, 1)), 0x0190);
    CHECK_EQ(rd32(pkt(o, 1).data(), 5), 110000002u);
}

TEST(ctl_slot_does_not_cast_on_a_far_target) {
    Config cfg;
    Controller c(cfg);
    WorldState w = slotWorld();  // X: Bash (range 1)
    addMob(w, 110000001, Cell{101, 100});
    addMob(w, 110000002, Cell{99, 100});
    c.tick(pad(kPadA), w, view(), 1000);
    c.tick(pad(), w, view(), 1100);
    CHECK_EQ(c.target(), 110000001u);
    w.apply(EvSetPos{110000001, Cell{100, 126}}, 1200);  // 3.0.11-beta.253: past kKeepReach
    TickOutput o = c.tick(pad(kPadX), w, view(), 1300);
    CHECK_EQ(c.target(), 110000002u);
    bool cast = false;
    for (const Bytes& p : o.packets) cast = cast || (pid(p) == 0x0072 && rd32(p.data(), 21) == 110000002u);
    CHECK(cast);
}

TEST(ctl_held_attack_leaves_monsters_beyond_reach_alone) {
    Controller c(Config{});
    WorldState w = world();  // the server shows monsters up to 35 cells away (uAthena area_size)
    addMob(w, 110000001, Cell{120, 100});
    TickOutput o = c.tick(pad(kPadA), w, view(), 1000);
    CHECK(o.rumble == Rumble::Denied);  // the press: no monster within reach
    CHECK(o.packets.empty());
    int packets = 0;
    int rumbles = 0;
    for (uint32_t t = 1016; t < 2000; t += 16) {
        o = c.tick(pad(kPadA), w, view(), t);
        packets += int(o.packets.size());
        rumbles += o.rumble != Rumble::None ? 1 : 0;
    }
    CHECK_EQ(packets, 0);
    CHECK_EQ(rumbles, 0);
    CHECK_EQ(c.target(), 0u);
    addMob(w, 110000002, Cell{104, 100});  // one comes into reach: the held A takes it
    o = c.tick(pad(kPadA), w, view(), 2100);
    CHECK_EQ(c.target(), 110000002u);
}

TEST(ctl_slot_with_only_a_far_monster_is_denied) {
    Controller c(Config{});
    WorldState w = slotWorld();  // X: Bash (range 1)
    addMob(w, 110000001, Cell{100, 120});
    TickOutput o = c.tick(pad(kPadX), w, view(), 1000);
    CHECK(o.rumble == Rumble::Denied);
    bool walk = false;
    for (const Bytes& p : o.packets) walk = walk || pid(p) == 0x00a7;
    CHECK(!walk);
    CHECK_EQ(c.target(), 0u);
}

// --- which monster a press goes for: the nearest, unless it is being fought or was picked with the right stick

// 3.0.11-beta.215 (the owner: «когда атакую моба ... отбегаю то активный моб переключается на ближайшего»): the press
// goes on with the monster fought before the stick walk (alive, in reach), not the nearest; one never fought (taken,
// no attack sent) gives way to the nearest as before
TEST(ctl_press_goes_on_with_the_monster_fought) {
    Controller c(Config{});
    WorldState w = world();  // we stand at (100, 100)
    addMob(w, 110000001, Cell{102, 100});
    c.tick(pad(kPadA), w, view(), 1000);  // fights 110000001
    c.tick(pad(), w, view(), 1100);
    PadState walk = pad();
    walk.lx = 1.0f;
    c.tick(walk, w, view(), 1200);  // the stick walk ends the fight; the monster stays remembered
    c.tick(pad(), w, view(), 1300);
    w.apply(EvSetPos{110000001, Cell{108, 100}}, 1400);
    addMob(w, 110000002, Cell{98, 101});  // now the nearest
    TickOutput o = c.tick(pad(kPadA), w, view(), 1500);
    CHECK_EQ(c.target(), 110000001u);
    CHECK(o.mark == 0u || o.mark == 110000001u);
}

TEST(ctl_press_takes_the_nearest_after_a_target_never_fought) {
    Controller c(Config{});
    WorldState w = world();
    w.apply(EvAction{kSelf, 0, 2}, 0);  // sitting: the press takes a target, sends no attack
    addMob(w, 110000001, Cell{102, 100});
    c.tick(pad(kPadA), w, view(), 1000);
    CHECK_EQ(c.target(), 110000001u);
    c.tick(pad(), w, view(), 1100);
    PadState walk = pad();
    walk.lx = 1.0f;
    w.apply(EvAction{kSelf, 0, 3}, 1150);  // stood up
    c.tick(walk, w, view(), 1200);
    c.tick(pad(), w, view(), 1300);
    w.apply(EvSetPos{110000001, Cell{108, 100}}, 1400);
    addMob(w, 110000002, Cell{98, 101});
    c.tick(pad(kPadA), w, view(), 1500);
    CHECK_EQ(c.target(), 110000002u);
}

TEST(ctl_press_keeps_the_monster_under_attack) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{103, 100});
    c.tick(pad(kPadA), w, view(), 1000);
    c.tick(pad(), w, view(), 1100);  // a tap fights it until it is gone
    addMob(w, 110000002, Cell{101, 100});  // a nearer one turns up
    c.tick(pad(kPadA), w, view(), 1200);
    CHECK_EQ(c.target(), 110000001u);
}

TEST(ctl_press_keeps_a_right_stick_pick) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{108, 100});  // east, 8 cells
    addMob(w, 110000002, Cell{98, 100});   // west, 2 cells
    c.tick(padR(1, 0), w, view(), 1000);   // picked on purpose
    c.tick(pad(), w, view(), 1100);
    c.tick(pad(kPadA), w, view(), 1200);
    CHECK_EQ(c.target(), 110000001u);
}

// 3.0.11-beta.215: a slot goes on with the monster it hit, not a newcomer nearer
TEST(ctl_slot_goes_on_with_the_monster_it_hit) {
    Controller c(Config{});
    WorldState w = slotWorld();  // X: Bash (range 1)
    addMob(w, 110000001, Cell{101, 100});
    c.tick(pad(kPadX), w, view(), 1000);  // Bash on the nearest: it becomes the target
    c.tick(pad(), w, view(), 1100);
    CHECK_EQ(c.target(), 110000001u);
    w.apply(EvSetPos{110000001, Cell{104, 100}}, 1200);
    addMob(w, 110000002, Cell{99, 100});
    TickOutput o = c.tick(pad(kPadX), w, view(), 1700);
    CHECK_EQ(c.target(), 110000001u);
    bool other = false;
    for (const Bytes& p : o.packets) other = other || (pid(p) == 0x0072 && rd32(p.data(), 21) == 110000002u);
    CHECK(!other);
}

TEST(ctl_slot_takes_the_nearest_after_a_target_never_hit) {
    Controller c(Config{});
    WorldState w = slotWorld();  // X: Bash (range 1)
    addMob(w, 110000001, Cell{104, 100});
    c.tick(pad(kPadX), w, view(), 1000);  // out of reach: a walk up, nothing hit yet
    c.tick(pad(), w, view(), 1100);
    CHECK_EQ(c.target(), 110000001u);
    PadState walk = pad();
    walk.lx = -1.0f;
    c.tick(walk, w, view(), 1200);  // the stick takes the legs: the walk up ends
    c.tick(pad(), w, view(), 1300);
    addMob(w, 110000002, Cell{99, 100});
    TickOutput o = c.tick(pad(kPadX), w, view(), 1700);
    CHECK_EQ(c.target(), 110000002u);
    bool cast = false;
    for (const Bytes& p : o.packets) cast = cast || (pid(p) == 0x0072 && rd32(p.data(), 21) == 110000002u);
    CHECK(cast);
}

TEST(ctl_press_logs_why_it_took_that_monster) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{103, 104});  // 5.0 in a straight line, 4 RO steps
    addMob(w, 110000002, Cell{95, 100});   // 5.0, 5 steps
    TickOutput o = c.tick(pad(kPadA), w, view(), 1000);
    CHECK_EQ(c.target(), 110000001u);
    bool told = false;
    for (const std::string& n : o.notes)
        told = told || (n.find("nearest of 2") != std::string::npos &&
                        n.find("110000001 at (103,104) 5.0") != std::string::npos &&
                        n.find("110000002 at (95,100) 5.0") != std::string::npos &&
                        n.find("we are at (100,100)") != std::string::npos);
    CHECK(told);
}

TEST(ctl_candidates_are_monsters_only) {
    Controller c(Config{});
    WorldState w = world();
    w.apply(EvActor{2000002, 7, 3, 150, Cell{101, 100}, Cell{101, 100}}, 0);          // player
    w.apply(EvActor{110000009, 1002, 100, 200, Cell{101, 101}, Cell{101, 101}}, 0);  // pet
    addMob(w, 110000001, Cell{105, 100});
    c.tick(pad(kPadA), w, view(), 100);
    CHECK_EQ(c.target(), 110000001u);
}

TEST(ctl_no_monsters_denied) {
    Controller c(Config{});
    WorldState w = world();
    TickOutput o = c.tick(pad(kPadA), w, view(), 100);
    CHECK_EQ(c.target(), 0u);
    CHECK(o.packets.empty());
    CHECK(o.rumble == Rumble::Denied);
}

TEST(ctl_held_attack_with_no_monsters_waits_quietly) {
    Controller c(Config{});
    WorldState w = world();
    TickOutput o = c.tick(pad(kPadA), w, view(), 1000);
    CHECK(o.rumble == Rumble::Denied);
    o = c.tick(pad(kPadA), w, view(), 1300);  // still held: no buzzing
    CHECK(o.rumble == Rumble::None);
    CHECK(o.packets.empty());
    addMob(w, 110000001, Cell{102, 100});
    o = c.tick(pad(kPadA), w, view(), 1600);  // one shows up while A is held
    CHECK_EQ(c.target(), 110000001u);
    CHECK_EQ(o.packets.size(), 1u);
    c.tick(pad(), w, view(), 1700);
    w.apply(EvVanish{110000001, 1}, 1800);
    c.tick(pad(), w, view(), 1900);
    CHECK(!c.attacking());
    addMob(w, 110000002, Cell{105, 100});
    o = c.tick(padR(1, 0), w, view(), 2000);  // picking a new target later does not attack it
    CHECK_EQ(c.target(), 110000002u);
    CHECK(o.packets.empty());
}

TEST(ctl_attack_throttled) {
    Controller c(Config{});  // 300 ms between attack requests
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 100});
    TickOutput o1 = c.tick(pad(kPadA), w, view(), 1000);
    c.tick(pad(), w, view(), 1050);
    TickOutput o2 = c.tick(pad(kPadA), w, view(), 1100);
    c.tick(pad(), w, view(), 1150);
    TickOutput o3 = c.tick(pad(kPadA), w, view(), 1400);
    CHECK_EQ(o1.packets.size(), 1u);
    CHECK(o2.packets.empty());
    CHECK_EQ(o3.packets.size(), 1u);
}

TEST(ctl_held_attack_gives_up_on_unreachable_target) {
    Controller c(Config{});  // give up after 4 s, blacklist for 10 s
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 100});  // e.g. an NPC with a monster sprite: our hits never land
    addMob(w, 110000002, Cell{105, 100});
    c.tick(pad(kPadA), w, view(), 1000);
    CHECK_EQ(c.target(), 110000001u);
    c.tick(pad(kPadA), w, view(), 3000);
    CHECK_EQ(c.target(), 110000001u);  // 2 s without hits: keep trying
    TickOutput o = c.tick(pad(kPadA), w, view(), 5000);
    CHECK_EQ(c.target(), 110000002u);  // 4 s without hits: the next one, since A is held
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(rd32(pkt(o, 0).data(), 5), 110000002u);
    w.apply(EvAction{kSelf, 110000002, 0}, 8000);  // our hit lands
    c.tick(pad(kPadA), w, view(), 9500);
    CHECK_EQ(c.target(), 110000002u);
    w.apply(EvVanish{110000002, 1}, 9600);  // it died
    c.tick(pad(kPadA), w, view(), 9700);
    CHECK_EQ(c.target(), 0u);  // 110000001 stays blacklisted until 15000
    c.tick(pad(kPadA), w, view(), 15000);
    CHECK_EQ(c.target(), 110000001u);
}

TEST(ctl_attack_tap_gives_up_without_taking_next) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 100});
    addMob(w, 110000002, Cell{105, 100});
    c.tick(pad(kPadA), w, view(), 1000);
    c.tick(pad(), w, view(), 1100);
    TickOutput o = c.tick(pad(), w, view(), 5000);
    CHECK_EQ(c.target(), 0u);
    CHECK(!c.attacking());
    CHECK(o.packets.empty());
}

TEST(ctl_walking_interrupts_attack) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 100});
    c.tick(pad(kPadA), w, view(), 1000);
    c.tick(pad(), w, view(), 1100);
    PadState p = pad();
    p.ly = -1.0f;
    c.tick(p, w, view(), 1500);
    TickOutput o = c.tick(pad(), w, view(), 2000);
    CHECK_EQ(o.packets.size(), 1u);  // only the stop request
    CHECK_EQ(pid(pkt(o, 0)), 0x00a7);
    CHECK_EQ(c.target(), 110000001u);  // the target stays for the next A
    CHECK(!c.attacking());
}

TEST(ctl_held_attack_resumes_after_walk) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 100});
    c.tick(pad(kPadA), w, view(), 1000);
    PadState p = pad(kPadA);
    p.lx = 1.0f;
    TickOutput o = c.tick(p, w, view(), 1500);
    CHECK(o.mouse.active);
    CHECK(o.packets.empty());  // no attack while walking
    o = c.tick(pad(kPadA), w, view(), 2000);  // stick released, A still held: stop, then attack again
    CHECK_EQ(o.packets.size(), 2u);
    CHECK_EQ(pid(pkt(o, 0)), 0x00a7);
    CHECK_EQ(pid(pkt(o, 1)), 0x0190);
}

TEST(ctl_held_attack_waits_while_sitting) {
    Controller c(Config{});
    WorldState w = world();
    w.apply(EvAction{kSelf, 0, 2}, 0);  // sitting
    addMob(w, 110000001, Cell{102, 100});
    TickOutput o = c.tick(pad(kPadA), w, view(), 1000);
    CHECK_EQ(c.target(), 110000001u);
    CHECK(o.packets.empty());
    w.apply(EvAction{kSelf, 0, 3}, 1100);  // stood up
    o = c.tick(pad(kPadA), w, view(), 1200);
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x0190);
}

TEST(ctl_timers_survive_tick_wraparound) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 100});
    addMob(w, 110000002, Cell{105, 100});
    const uint32_t t0 = 0xFFFFFC18u;  // GetTickCount() wraps 1000 ms later
    c.tick(pad(kPadA), w, view(), t0);
    CHECK_EQ(c.target(), 110000001u);
    c.tick(pad(kPadA), w, view(), t0 + 3000u);  // past zero, 3 s elapsed
    CHECK_EQ(c.target(), 110000001u);
    c.tick(pad(kPadA), w, view(), t0 + 4000u);  // 4 s without hits
    CHECK_EQ(c.target(), 110000002u);
}

TEST(ctl_skill_during_attack_resumes_it) {
    Controller c(Config{});
    WorldState w = slotWorld();
    addMob(w, 110000001, Cell{103, 100});  // within Fire Bolt's 9 cells
    c.tick(pad(kPadA), w, view(), 1000);
    c.tick(pad(), w, view(), 1100);
    w.apply(EvAction{kSelf, 110000001, 0}, 1500);         // our hit
    TickOutput o = c.tick(pad(kPadUp), w, view(), 2000);  // F7: Fire Bolt; the server ends the attack for it
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x0072);
    CHECK(c.tick(pad(), w, view(), 2200).packets.empty());
    o = c.tick(pad(), w, view(), 2300);  // 300 ms after the skill: the attack is asked for again
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x0190);
    CHECK_EQ(rd32(pkt(o, 0).data(), 5), 110000001u);
}

TEST(ctl_client_skill_during_attack_resumes_it) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 100});
    c.tick(pad(kPadA), w, view(), 1000);
    c.tick(pad(), w, view(), 1100);
    w.apply(EvAction{kSelf, 110000001, 0}, 1500);
    c.onClientSkill(1600);  // a skill from the keyboard ends the attack too
    CHECK(c.tick(pad(), w, view(), 1800).packets.empty());
    TickOutput o = c.tick(pad(), w, view(), 1900);
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x0190);
    Controller calm(Config{});
    calm.onClientSkill(100);  // not attacking: nothing to resume
    CHECK(calm.tick(pad(), w, view(), 500).packets.empty());
}

TEST(ctl_attack_asked_again_when_hits_stop) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 100});
    c.tick(pad(kPadA), w, view(), 1000);
    c.tick(pad(), w, view(), 1100);
    w.apply(EvAction{kSelf, 110000001, 0}, 1500);  // our hit
    CHECK(c.tick(pad(), w, view(), 2400).packets.empty());  // 0.9 s since the hit: fine
    TickOutput o = c.tick(pad(), w, view(), 2500);         // 1 s without a hit: the attack stopped somehow
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x0190);
    CHECK(c.tick(pad(), w, view(), 2600).packets.empty());
    w.apply(EvSelfWalk{Cell{100, 100}, Cell{101, 100}}, 3400);  // the client walks us up to it
    CHECK(c.tick(pad(), w, view(), 3500).packets.empty());     // a request would stop that walk
    o = c.tick(pad(), w, view(), 3600);                        // arrived, still no hit: ask again
    CHECK_EQ(o.packets.size(), 1u);
}

TEST(ctl_give_up_counts_from_the_first_request) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 100});  // our hits never land
    c.tick(pad(kPadA), w, view(), 1000);
    c.tick(pad(), w, view(), 1100);
    CHECK_EQ(c.tick(pad(), w, view(), 2000).packets.size(), 1u);  // asked again
    CHECK_EQ(c.tick(pad(), w, view(), 3000).packets.size(), 1u);  // and again
    c.tick(pad(), w, view(), 5000);  // 4 s after the first request: give up anyway
    CHECK_EQ(c.target(), 0u);
}

TEST(ctl_mouse_click_hands_the_fight_to_the_mouse) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 100});
    c.tick(pad(kPadA), w, view(), 1000);
    c.tick(pad(), w, view(), 1100);
    ViewInfo clicked = view();
    clicked.mouseClicked = true;  // the player clicked with the real mouse, e.g. to walk away
    c.tick(pad(), w, clicked, 1200);
    CHECK(!c.attacking());
    CHECK_EQ(c.target(), 110000001u);  // the target stays for A and the skills
    CHECK(c.tick(pad(), w, view(), 3000).packets.empty());  // nothing pulls the player back
}

// --- slots ---

TEST(ctl_slot_buttons_cover_the_first_row) {
    Controller c(Config{});
    {  // 3.0.24-beta.56: LB's default the skill wheel now - its F6 as a layout of the player's own here
        Bindings own = defaultBindings();
        for (size_t i = 0; i < kBindableCount; ++i)
            if (kBindableButtons[i] == kPadLB) own[i] = Action{Action::Kind::Slot, 5};
        c.setBindings(own);
    }
    WorldState w = slotWorld();
    addMob(w, 110000001, Cell{101, 100});
    uint32_t t = 1000;
    auto tap = [&](const PadState& p) {  // 3.0.11-beta.145: a ground skill goes out at the release - both ticks'
        TickOutput o = c.tick(p, w, view(), t);
        const TickOutput up = c.tick(pad(), w, view(), t + 10);
        o.packets.insert(o.packets.end(), up.packets.begin(), up.packets.end());
        if (o.rumble == Rumble::None) o.rumble = up.rumble;
        t += 200;
        return o;
    };
    auto one = [](const TickOutput& o, uint16_t id) { return o.packets.size() == 1 && pid(pkt(o, 0)) == id; };
    TickOutput o = tap(pad(kPadX));  // F1: Bash on the nearest monster, which becomes the target
    CHECK(one(o, 0x0072) && rd16(pkt(o, 0).data(), 10) == 5);
    CHECK_EQ(c.target(), 110000001u);
    o = tap(pad(kPadY));  // F2: Heal on ourselves
    CHECK(one(o, 0x0072) && rd16(pkt(o, 0).data(), 10) == 28 && rd32(pkt(o, 0).data(), 21) == kSelf);
    o = tap(pad(kPadB));  // F3: Safety Wall under ourselves
    CHECK(one(o, 0x0113) && rd16(pkt(o, 0).data(), 9) == 12 && rd16(pkt(o, 0).data(), 12) == 100);
    o = tap(pad(kPadRB));  // F4: Thunderstorm on the target's cell
    CHECK(one(o, 0x0113) && rd16(pkt(o, 0).data(), 9) == 21 && rd16(pkt(o, 0).data(), 12) == 101);
    o = tap(padRT(0));  // F5: Red Potion
    CHECK(one(o, 0x009f));
    o = tap(pad(kPadLB));  // F6: Orange Potion, none in the inventory
    CHECK(o.packets.empty() && o.rumble == Rumble::Denied);
    o = tap(pad(kPadUp));  // F7: Fire Bolt on the target
    CHECK(one(o, 0x0072) && rd16(pkt(o, 0).data(), 10) == 19 && rd32(pkt(o, 0).data(), 21) == 110000001u);
    o = tap(pad(kPadRight));  // F8: empty
    CHECK(o.packets.empty() && o.rumble == Rumble::Denied);
    Bindings b = defaultBindings();  // 0.7: D-pad down talks to NPCs by default; F9 there as before
    for (size_t i = 0; i < kBindableCount; ++i)
        if (kBindableButtons[i] == kPadDown) b[i] = Action{Action::Kind::Slot, 8};
    c.setBindings(b);
    o = tap(pad(kPadDown));  // F9: Ankle Snare, next to us towards the target
    CHECK(one(o, 0x0113) && rd16(pkt(o, 0).data(), 9) == 117);
    CHECK(!c.attacking());  // no button but A starts an attack
}

TEST(ctl_slot_press_note_says_what_went_out) {
    Controller c(Config{});
    WorldState w = slotWorld();
    TickOutput o = c.tick(pad(kPadY), w, view(), 1000);  // F2: Heal
    CHECK(!o.notes.empty() && o.notes.back() == "F2: skill 28 lv 5");
    o = c.tick(pad(kPadY), w, view(), 1250);  // the held repeat stays quiet
    CHECK_EQ(o.packets.size(), 1u);
    CHECK(o.notes.empty());
    o = c.tick(padRT(0), w, view(), 1400);  // F5: Red Potion
    CHECK(!o.notes.empty() && o.notes.back() == "F5: item 501");
}

// --- 3.0.11-beta.85: a support skill on a party member (the concept's «Выбор цели навыка») ---

namespace {
constexpr uint32_t kMate = 2000002, kMate2 = 2000003, kAway = 2000004;
WorldState partyWorld() {
    WorldState w = slotWorld();
    w.apply(EvActor{kMate, 4, 0, 150, Cell{103, 100}, Cell{103, 100}}, 0);   // an acolyte 3 cells away
    w.apply(EvActor{kMate2, 7, 0, 150, Cell{100, 120}, Cell{100, 120}}, 0);  // a knight 20 cells away
    return w;
}
}  // namespace

TEST(ctl_support_skill_waits_for_a_party_member) {
    Controller c(Config{});
    WorldState w = partyWorld();
    c.setFriends({kMate, kMate2, kAway});  // kAway: in the party, not in sight - not offered
    TickOutput o = c.tick(pad(kPadY), w, view(), 1000);  // F2: Heal - whom?
    CHECK(o.packets.empty());
    CHECK_EQ(c.choosing(), kMate);
    CHECK(!o.notes.empty() && o.notes.back() == "F2: skill 28 - whom? 3 to choose");
    c.tick(pad(), w, view(), 1100);
    o = c.tick(pad(kPadA), w, view(), 1200);  // A: on the chosen one
    CHECK(o.packets.size() == 1 && pid(pkt(o, 0)) == 0x0072 && rd16(pkt(o, 0).data(), 10) == 28 &&
          rd32(pkt(o, 0).data(), 21) == kMate);
    CHECK_EQ(c.choosing(), 0u);
    c.tick(pad(kPadA), w, view(), 1300);
    CHECK(!c.attacking());  // A cast; held on, it does not attack
}

TEST(ctl_support_skill_again_casts_on_the_character) {
    Controller c(Config{});
    WorldState w = partyWorld();
    c.setFriends({kMate});
    c.tick(pad(kPadY), w, view(), 1000);
    c.tick(pad(), w, view(), 1100);
    CHECK_EQ(c.choosing(), kMate);
    TickOutput o = c.tick(pad(kPadY), w, view(), 1200);  // the skill's own button again: on the character
    CHECK(o.packets.size() == 1 && rd32(pkt(o, 0).data(), 21) == kSelf);
    CHECK_EQ(c.choosing(), 0u);
    o = c.tick(pad(kPadY), w, view(), 1700);  // held on: no repeat until pressed again
    CHECK(o.packets.empty());
}

TEST(ctl_support_choice_moves_with_the_dpad_and_cancels) {
    Controller c(Config{});
    WorldState w = partyWorld();
    c.setFriends({kMate, kMate2});
    uint32_t t = 1000;
    auto tap = [&](uint16_t b) {
        TickOutput o = c.tick(pad(b), w, view(), t);
        c.tick(pad(), w, view(), t + 10);
        t += 100;
        return o;
    };
    tap(kPadY);
    CHECK_EQ(c.choosing(), kMate);
    CHECK(tap(kPadDown).packets.empty());  // D-pad down: the next one, no talking to an NPC
    CHECK_EQ(c.choosing(), kMate2);
    tap(kPadDown);
    CHECK_EQ(c.choosing(), kSelf);  // the character last
    tap(kPadDown);
    CHECK_EQ(c.choosing(), kMate);  // round again
    tap(kPadUp);
    CHECK_EQ(c.choosing(), kSelf);
    TickOutput o = tap(kPadX);  // another skill's button does nothing meanwhile
    CHECK(o.packets.empty());
    CHECK_EQ(c.choosing(), kSelf);
    o = tap(kPadB);  // B: cancelled, its own slot (F3) not used
    CHECK(o.packets.empty());
    CHECK_EQ(c.choosing(), 0u);
    CHECK(!o.notes.empty() && o.notes.back() == "F2: the choice cancelled");
}

TEST(ctl_support_choice_far_member_walks_up) {
    Controller c(Config{});
    WorldState w = partyWorld();
    c.setFriends({kMate2});  // 20 cells away, Heal reaches 9
    c.tick(pad(kPadY), w, view(), 1000);
    c.tick(pad(), w, view(), 1100);
    TickOutput o = c.tick(pad(kPadA), w, view(), 1200);
    CHECK(c.approaching());
    CHECK(!o.notes.empty() && o.notes.back() == "approaching for skill 28");
}

TEST(ctl_support_choice_ends_by_start_and_by_time) {
    Controller c(Config{});
    WorldState w = partyWorld();
    c.setFriends({kMate});
    c.tick(pad(kPadY), w, view(), 1000);
    c.tick(pad(), w, view(), 1100);
    c.tick(pad(kPadStart), w, view(), 1200);  // Start: cancelled (the runtime opens no menu meanwhile)
    CHECK_EQ(c.choosing(), 0u);
    c.tick(pad(), w, view(), 1300);
    c.tick(pad(kPadY), w, view(), 2000);
    c.tick(pad(), w, view(), 2100);
    CHECK_EQ(c.choosing(), kMate);
    TickOutput o = c.tick(pad(), w, view(), 10100);  // 8 s: given up
    CHECK_EQ(c.choosing(), 0u);
    CHECK(!o.notes.empty() && o.notes.back() == "F2: the choice timed out");
}

TEST(ctl_support_choice_ends_when_a_window_takes_the_pad) {
    Controller c(Config{});
    WorldState w = partyWorld();
    c.setFriends({kMate});
    c.tick(pad(kPadY), w, view(), 1000);
    CHECK_EQ(c.choosing(), kMate);
    ViewInfo menu = view();
    menu.paused = true;  // the menu or «Довідник» has the pad
    TickOutput o = c.tick(pad(), w, menu, 1100);
    CHECK_EQ(c.choosing(), 0u);
    CHECK(!o.notes.empty() && o.notes.front() == "F2: the choice cancelled");
}

TEST(ctl_support_skill_alone_casts_at_once) {
    Controller c(Config{});
    WorldState w = partyWorld();
    c.setFriends({kAway});  // nobody of the party in sight: on the character at once, as before
    TickOutput o = c.tick(pad(kPadY), w, view(), 1000);
    CHECK(o.packets.size() == 1 && rd32(pkt(o, 0).data(), 21) == kSelf);
    CHECK_EQ(c.choosing(), 0u);
}

TEST(ctl_triggers_have_hysteresis) {
    Controller c(Config{});
    WorldState w = slotWorld();
    PadState p = pad();
    p.rt = 0.6f;  // past half-way: F5
    CHECK_EQ(c.tick(p, w, view(), 1000).packets.size(), 1u);
    p.rt = 0.45f;  // eased off a little: still held, no new press
    CHECK(c.tick(p, w, view(), 1100).packets.empty());
    p.rt = 0.2f;  // released
    c.tick(p, w, view(), 1200);
    p.rt = 0.6f;  // pressed again
    CHECK_EQ(c.tick(p, w, view(), 1300).packets.size(), 1u);
}

TEST(ctl_held_slot_repeats) {
    Controller c(Config{});  // every 250 ms
    WorldState w = slotWorld();
    CHECK_EQ(c.tick(pad(kPadY), w, view(), 1000).packets.size(), 1u);  // Heal
    CHECK(c.tick(pad(kPadY), w, view(), 1100).packets.empty());
    CHECK_EQ(c.tick(pad(kPadY), w, view(), 1250).packets.size(), 1u);
    CHECK(c.tick(pad(kPadY), w, view(), 1400).packets.empty());
    CHECK_EQ(c.tick(pad(kPadY), w, view(), 1500).packets.size(), 1u);
    Config once;
    once.repeatMs = 0;
    Controller c2(once);
    CHECK_EQ(c2.tick(pad(kPadY), w, view(), 1000).packets.size(), 1u);
    CHECK(c2.tick(pad(kPadY), w, view(), 2000).packets.empty());
}

TEST(ctl_held_slot_waits_while_approaching) {
    Controller c(Config{});
    WorldState w = slotWorld();
    addMob(w, 110000001, Cell{105, 100});
    TickOutput o = c.tick(pad(kPadX), w, view(), 1000);  // Bash, range 1: walk there first
    CHECK(c.approaching());
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x00a7);
    o = c.tick(pad(kPadX), w, view(), 1300);  // held: no repeat on the way, only the next step
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x00a7);
    w.apply(EvSetPos{kSelf, Cell{104, 100}}, 1400);
    o = c.tick(pad(kPadX), w, view(), 1450);  // arrived: the Bash goes out
    CHECK(!c.approaching());
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x0072);
    CHECK(c.tick(pad(kPadX), w, view(), 1460).packets.empty());  // the slot just fired
    o = c.tick(pad(kPadX), w, view(), 1710);
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x0072);
}

TEST(ctl_no_walking_up_while_the_stick_walks) {
    Controller c(Config{});
    WorldState w = slotWorld();
    addMob(w, 110000001, Cell{112, 100});  // 12 cells east: beyond Fire Bolt's 9
    PadState p = pad(kPadUp);              // F7: Fire Bolt while walking west, away from it
    p.lx = -1.0f;
    TickOutput o = c.tick(p, w, view(), 1000);
    CHECK(!c.approaching());
    CHECK(o.packets.empty());  // no walk towards it, against the stick
    CHECK(o.rumble == Rumble::Denied);
    CHECK_EQ(c.target(), 0u);
    w.apply(EvSetPos{110000001, Cell{108, 100}}, 1200);  // it came within range
    o = c.tick(p, w, view(), 1250);                     // F7 still held: the repeat casts while we walk on
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x0072);
    CHECK(o.mouse.active && o.mouse.lmb);
}

TEST(ctl_no_pickup_walk_while_the_stick_walks) {
    Controller c(Config{});
    WorldState w = world();
    w.apply(EvGroundItem{4242, 909, Cell{104, 100}}, 0);  // 4 cells away
    PadState p = padLT(0);
    p.lx = -1.0f;
    TickOutput o = c.tick(p, w, view(), 1000);
    CHECK(!c.approaching());
    CHECK(o.packets.empty());
    CHECK(o.rumble == Rumble::Denied);
    w.apply(EvGroundItem{4243, 909, Cell{99, 100}}, 1100);  // one right next to us
    o = c.tick(p, w, view(), 1250);                        // LT still held: picked up on the way
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x00f5);
}

TEST(ctl_held_potion_repeats_during_a_walk_up) {
    Controller c(Config{});
    WorldState w = slotWorld();
    addMob(w, 110000001, Cell{105, 100});
    TickOutput o = c.tick(padRT(kPadX), w, view(), 1000);  // F1 Bash walks up; F5 Red Potion
    CHECK(c.approaching());
    CHECK_EQ(o.packets.size(), 2u);
    o = c.tick(padRT(kPadX), w, view(), 1250);  // both held: the potion repeats, the Bash waits for its walk
    CHECK(c.approaching());
    bool potion = false;
    for (const Bytes& b : o.packets) potion = potion || pid(b) == 0x009f;
    CHECK(potion);
}

TEST(ctl_held_repeat_never_takes_over_another_walk_up) {
    Controller c(Config{});
    WorldState w = slotWorld();
    addMob(w, 110000001, Cell{112, 100});          // 12 cells: Bash and Fire Bolt both need a walk up
    c.tick(pad(kPadX), w, view(), 1000);           // F1: Bash walks up
    c.tick(pad(kPadX | kPadUp), w, view(), 1100);  // F7 pressed too: a new press takes over
    TickOutput o = c.tick(pad(kPadX | kPadUp), w, view(), 1250);  // F1's repeat must not take it back
    CHECK(c.approaching());
    bool bash = false;
    for (const std::string& n : o.notes) bash = bash || n.find("skill 5") != std::string::npos;
    CHECK(!bash);
}

TEST(ctl_slot_throttle_is_per_slot) {
    Controller c(Config{});
    WorldState w = slotWorld();
    TickOutput o = c.tick(padRT(kPadY), w, view(), 1000);  // two slots at once: both go out
    CHECK_EQ(o.packets.size(), 2u);
    c.tick(pad(), w, view(), 1050);
    o = c.tick(pad(kPadY), w, view(), 1100);  // the same slot again 100 ms later: too soon
    CHECK(o.packets.empty());
    CHECK(o.rumble == Rumble::None);
    c.tick(pad(), w, view(), 1120);
    CHECK_EQ(c.tick(pad(kPadY), w, view(), 1160).packets.size(), 1u);
}

TEST(ctl_slot_enemy_skill_targets_nearest_then_approaches) {
    Controller c(Config{});
    WorldState w = slotWorld();
    addMob(w, 110000001, Cell{105, 100});  // distance 5
    TickOutput o = c.tick(pad(kPadUp), w, view(), 1000);  // F7: Fire Bolt, range 9
    CHECK_EQ(c.target(), 110000001u);
    CHECK_EQ(o.mark, 110000001u);
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x0072);
    CHECK_EQ(rd16(pkt(o, 0).data(), 10), 19);
    CHECK_EQ(rd32(pkt(o, 0).data(), 21), 110000001u);
    c.tick(pad(), w, view(), 1100);
    o = c.tick(pad(kPadX), w, view(), 1300);  // F1: Bash, range 1: walk first
    CHECK(c.approaching());
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x00a7);
    CHECK(decodePos3(pkt(o, 0).data(), 5) == (Cell{105, 100}));
    w.apply(EvSetPos{kSelf, Cell{104, 100}}, 1400);  // arrived next to it
    o = c.tick(pad(), w, view(), 1450);
    CHECK(!c.approaching());
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x0072);
    CHECK_EQ(rd16(pkt(o, 0).data(), 10), 5);
}

TEST(ctl_empty_slot_hint_when_server_sent_no_bar) {
    Controller c(Config{});
    WorldState w = world();  // the server never sent 0x02b9 (HOTKEY_SAVING off)
    TickOutput o = c.tick(pad(kPadX), w, view(), 1000);
    CHECK(o.rumble == Rumble::Denied);
    CHECK(!o.notes.empty() && o.notes.back().find("hotkey bar") != std::string::npos);
    Controller c2(Config{});
    WorldState known = slotWorld();  // the bar arrived; F8 is just empty
    o = c2.tick(pad(kPadRight), known, view(), 1000);
    CHECK(!o.notes.empty() && o.notes.back().find("hotkey bar") == std::string::npos);
}

TEST(ctl_slot_denial_says_why_for_the_client_bar) {
    Controller c(Config{});
    WorldState w = world();
    std::array<ClientBarSlot, kClientBarSlots> bar{};
    bar[0].kind = ClientBarSlot::Kind::Skill;
    bar[0].name = "AC_DOUBLE";  // on the client's bar, but not in the skill list the server sent
    w.setClientBar(bar);
    TickOutput o = c.tick(pad(kPadX), w, view(), 1000);
    CHECK(o.rumble == Rumble::Denied);
    CHECK(!o.notes.empty() && o.notes.back().find("AC_DOUBLE") != std::string::npos);
}

TEST(ctl_held_empty_slot_stays_quiet) {
    Controller c(Config{});
    WorldState w = slotWorld();
    TickOutput o = c.tick(pad(kPadRight), w, view(), 1000);  // F8 is empty
    CHECK(o.rumble == Rumble::Denied);
    o = c.tick(pad(kPadRight), w, view(), 1300);  // held: no buzzing every 250 ms
    CHECK(o.rumble == Rumble::None);
    CHECK(o.notes.empty());
}

// --- LT: pickup, D-pad left: sit ---

TEST(ctl_pickup_nearest_with_approach) {
    Controller c(Config{});
    WorldState w = world();
    w.apply(EvGroundItem{4242, 909, Cell{104, 100}}, 0);  // distance 4
    w.apply(EvGroundItem{4243, 909, Cell{100, 101}}, 0);  // distance 1
    w.apply(EvGroundItem{4244, 909, Cell{120, 100}}, 0);  // distance 20: out of reach
    TickOutput o = c.tick(padLT(0), w, view(), 1000);
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x00f5);
    CHECK_EQ(rd32(pkt(o, 0).data(), 4), 4243u);
    c.tick(pad(), w, view(), 1010);
    w.apply(EvGroundItemGone{4243}, 1020);
    o = c.tick(padLT(0), w, view(), 1100);
    CHECK(c.approaching());
    CHECK_EQ(pid(pkt(o, 0)), 0x00a7);
    o = c.tick(pad(), w, view(), 1200);  // 100 ms: no new step yet
    CHECK(o.packets.empty());
    o = c.tick(pad(), w, view(), 1350);  // 250 ms: step again
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x00a7);
    w.apply(EvSetPos{kSelf, Cell{103, 100}}, 1400);
    o = c.tick(pad(), w, view(), 1450);
    CHECK_EQ(pid(pkt(o, 0)), 0x00f5);
    CHECK_EQ(rd32(pkt(o, 0).data(), 4), 4242u);
    CHECK(!c.approaching());
}

TEST(ctl_held_pickup_takes_items_one_by_one) {
    Controller c(Config{});
    WorldState w = world();
    w.apply(EvGroundItem{4242, 909, Cell{101, 100}}, 0);
    w.apply(EvGroundItem{4243, 909, Cell{100, 101}}, 0);
    TickOutput o = c.tick(padLT(0), w, view(), 1000);
    CHECK_EQ(rd32(pkt(o, 0).data(), 4), 4242u);  // equally close: the lower id
    w.apply(EvGroundItemGone{4242}, 1100);
    o = c.tick(padLT(0), w, view(), 1250);
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(rd32(pkt(o, 0).data(), 4), 4243u);
}

TEST(ctl_held_pickup_moves_past_an_item_it_cannot_take) {
    Controller c(Config{});
    WorldState w = world();
    w.apply(EvGroundItem{4242, 909, Cell{101, 100}}, 0);  // someone else's loot: the server keeps refusing it
    w.apply(EvGroundItem{4243, 909, Cell{102, 100}}, 0);
    const PadState lt = padLT(0);
    CHECK_EQ(rd32(pkt(c.tick(lt, w, view(), 1000), 0).data(), 4), 4242u);
    CHECK_EQ(rd32(pkt(c.tick(lt, w, view(), 1250), 0).data(), 4), 4242u);  // tried again
    TickOutput o = c.tick(lt, w, view(), 2000);  // a second on it and it is still there: the next one
    CHECK(c.approaching());
    CHECK_EQ(pid(pkt(o, 0)), 0x00a7);
    c.tick(pad(), w, view(), 2100);
    o = c.tick(lt, w, view(), 2200);  // a new press gives it another try
    CHECK_EQ(pid(pkt(o, 0)), 0x00f5);
    CHECK_EQ(rd32(pkt(o, 0).data(), 4), 4242u);
}

TEST(ctl_held_pickup_waits_after_a_walk_up) {
    Controller c(Config{});
    WorldState w = world();
    w.apply(EvGroundItem{4242, 909, Cell{104, 100}}, 0);
    c.tick(padLT(0), w, view(), 1000);
    CHECK(c.approaching());
    w.apply(EvSetPos{kSelf, Cell{103, 100}}, 1400);
    TickOutput o = c.tick(padLT(0), w, view(), 1450);  // arrived: picked up
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x00f5);
    CHECK(c.tick(padLT(0), w, view(), 1460).packets.empty());  // not a second request right behind it
}

TEST(ctl_pickup_nothing_denied_and_approach_timeout) {
    Controller c(Config{});
    WorldState w = world();
    TickOutput o = c.tick(padLT(0), w, view(), 1000);
    CHECK(o.rumble == Rumble::Denied);
    c.tick(pad(), w, view(), 1010);
    w.apply(EvGroundItem{4242, 909, Cell{108, 100}}, 1020);
    c.tick(padLT(0), w, view(), 1100);
    CHECK(c.approaching());
    c.tick(pad(), w, view(), 6100);  // 5 s and still not there
    CHECK(!c.approaching());
}

TEST(ctl_stick_cancels_approach) {
    Controller c(Config{});
    WorldState w = world();
    w.apply(EvGroundItem{4242, 909, Cell{108, 100}}, 0);
    c.tick(padLT(0), w, view(), 1000);
    CHECK(c.approaching());
    PadState p = pad();
    p.lx = 1.0f;
    c.tick(p, w, view(), 1100);
    CHECK(!c.approaching());
}

TEST(ctl_sit_stand_on_dpad_left) {
    Controller c(Config{});
    WorldState w = world();
    TickOutput o = c.tick(pad(kPadLeft), w, view(), 1000);
    CHECK_EQ(pid(pkt(o, 0)), 0x0190);
    CHECK_EQ(pkt(o, 0)[18], 2);  // sit
    c.tick(pad(), w, view(), 1010);
    w.apply(EvAction{kSelf, 0, 2}, 1050);  // the server confirms: sitting
    o = c.tick(pad(kPadLeft), w, view(), 1100);
    CHECK_EQ(pkt(o, 0)[18], 3);  // stand
    CHECK(c.tick(pad(kPadLeft), w, view(), 1500).packets.empty());  // held: no repeat
}

// --- R3 and the right stick ---

TEST(ctl_l3_clears_target_and_stops_attack) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 100});
    c.tick(pad(kPadA), w, view(), 1000);
    c.tick(pad(), w, view(), 1100);
    TickOutput o = c.tick(pad(kPadL3), w, view(), 1200);
    CHECK_EQ(c.target(), 0u);
    CHECK(!c.attacking());
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x0118);
    CHECK(o.rumble == Rumble::TargetCleared);
    c.tick(pad(), w, view(), 1300);
    o = c.tick(pad(kPadL3), w, view(), 1400);  // nothing to clear
    CHECK(o.packets.empty());
    CHECK(o.rumble == Rumble::None);
}

TEST(ctl_l3_also_stops_a_walk_up) {
    Controller c(Config{});
    WorldState w = slotWorld();
    addMob(w, 110000001, Cell{112, 100});  // out of Fire Bolt's range
    c.tick(pad(kPadUp), w, view(), 1000);  // walking up to cast
    CHECK(c.approaching());
    w.apply(EvSelfWalk{Cell{100, 100}, Cell{111, 100}}, 1050);  // the server walks us
    c.tick(pad(), w, view(), 1100);
    TickOutput o = c.tick(pad(kPadL3), w, view(), 1300);
    CHECK(!c.approaching());
    CHECK_EQ(o.packets.size(), 2u);
    CHECK_EQ(pid(pkt(o, 0)), 0x0118);
    CHECK_EQ(pid(pkt(o, 1)), 0x00a7);  // and stop: two cells on from (101,100), not behind the server
    CHECK(decodePos3(pkt(o, 1).data(), 5) == (Cell{103, 100}));
}

TEST(ctl_right_stick_picks_in_direction) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{105, 100});  // east
    addMob(w, 110000002, Cell{100, 106});  // north
    TickOutput o = c.tick(padR(1, 0), w, view(), 1000);
    CHECK_EQ(c.target(), 110000001u);
    CHECK(o.rumble == Rumble::TargetSwitch);
    CHECK_EQ(o.mark, 110000001u);
    CHECK(o.packets.empty());  // choosing is not attacking
    CHECK(!c.attacking());
    o = c.tick(padR(0, 1), w, view(), 1100);  // stick up: north
    CHECK_EQ(c.target(), 110000002u);
    CHECK_EQ(o.mark, 110000002u);
    c.tick(pad(), w, view(), 1200);  // released: the choice stays
    CHECK_EQ(c.target(), 110000002u);
    o = c.tick(padR(0, -1), w, view(), 1300);  // nothing to the south
    CHECK_EQ(c.target(), 110000002u);
    CHECK(o.rumble == Rumble::None);
}

// 3.0.11-beta.87 (the concept's stage 3): a light tilt of the right stick shows where a push would take the aim (a
// dashed ring under it) and changes nothing; a push takes it
TEST(ctl_right_stick_light_tilt_previews_the_next_target) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{105, 100});  // east
    addMob(w, 110000002, Cell{100, 106});  // north
    c.tick(padR(1, 0), w, view(), 1000);
    c.tick(pad(), w, view(), 1100);
    CHECK_EQ(c.target(), 110000001u);
    CHECK_EQ(c.preview(), 0u);
    TickOutput o = c.tick(padR(0, 0.45f), w, view(), 1200);  // a light tilt north
    CHECK_EQ(c.preview(), 110000002u);
    CHECK_EQ(c.target(), 110000001u);
    CHECK(o.rumble == Rumble::None);
    c.tick(padR(1, 0.1f), w, view(), 1300);  // a push east, at the target: no preview of it
    CHECK_EQ(c.preview(), 0u);
    c.tick(pad(), w, view(), 1400);
    c.tick(padR(0, 0.45f), w, view(), 1500);
    c.tick(padR(0, 0.9f), w, view(), 1600);  // pushed on: taken
    CHECK_EQ(c.target(), 110000002u);
    CHECK_EQ(c.preview(), 0u);
    c.tick(pad(), w, view(), 1700);
    CHECK_EQ(c.preview(), 0u);  // let go: none
}

TEST(ctl_right_stick_thresholds_and_switch_margin) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{105, 100});  // east, aim score 10
    addMob(w, 110000002, Cell{104, 101});  // 14 degrees north of east, 4.1 cells
    c.tick(padR(0.5f, 0), w, view(), 1000);  // below 0.6: not aiming yet
    CHECK_EQ(c.target(), 0u);
    c.tick(padR(1, 0), w, view(), 1100);
    CHECK_EQ(c.target(), 110000001u);
    c.tick(padR(1, 0.15f), w, view(), 1200);  // the other one is better now, but only by 4.8
    CHECK_EQ(c.target(), 110000001u);
    c.tick(padR(1, 0.25f), w, view(), 1300);  // straight at it: better by 15.8
    CHECK_EQ(c.target(), 110000002u);
    c.tick(padR(0.5f, 0), w, view(), 1400);  // 0.5 keeps aiming once started (off below 0.35)
    CHECK_EQ(c.target(), 110000001u);
    c.tick(padR(0.3f, 0), w, view(), 1500);  // let go
    c.tick(padR(0, 0.5f), w, view(), 1600);  // 0.5 does not start aiming again
    CHECK_EQ(c.target(), 110000001u);
}

TEST(ctl_right_stick_redirects_running_attack) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 100});  // east, nearest
    addMob(w, 110000002, Cell{100, 103});  // north
    c.tick(pad(kPadA), w, view(), 1000);
    CHECK_EQ(c.target(), 110000001u);
    c.tick(pad(), w, view(), 1100);
    TickOutput o = c.tick(padR(0, 1), w, view(), 1400);
    CHECK_EQ(c.target(), 110000002u);
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x0190);
    CHECK_EQ(rd32(pkt(o, 0).data(), 5), 110000002u);
}

TEST(ctl_new_target_cancels_a_walk_up_to_the_old_one) {
    Controller c(Config{});
    WorldState w = slotWorld();
    addMob(w, 110000001, Cell{112, 100});  // east, the nearest, out of Fire Bolt's range
    addMob(w, 110000002, Cell{100, 114});  // north, farther
    c.tick(pad(kPadUp), w, view(), 1000);  // walking up to cast Fire Bolt at the east one
    CHECK(c.approaching());
    c.tick(pad(), w, view(), 1100);
    c.tick(padR(0, 1), w, view(), 1200);  // the right stick picks the north one
    CHECK_EQ(c.target(), 110000002u);
    CHECK(!c.approaching());  // the Fire Bolt does not go to the old one
}

TEST(ctl_r3_switches_the_right_stick_to_the_camera) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{105, 100});  // east
    TickOutput o = c.tick(pad(kPadR3), w, view(), 1000);
    CHECK(c.cameraMode());
    CHECK(o.rumble == Rumble::CameraOn);
    float turned = 0;
    for (uint32_t t = 1100; t <= 1600; t += 50) turned += c.tick(padR(1, 0), w, view(), t).camera.turnDeg;
    CHECK_EQ(c.target(), 0u);  // the stick turns the camera now, it picks nothing
    CHECK(turned > 40.0f && turned < 80.0f);  // about half a second at full speed
    float back = 0;
    for (uint32_t t = 1650; t <= 2150; t += 50) back += c.tick(padR(-1, 0), w, view(), t).camera.turnDeg;
    CHECK(back < -40.0f);
    c.tick(pad(), w, view(), 2200);
    o = c.tick(pad(kPadR3), w, view(), 2300);
    CHECK(!c.cameraMode());
    CHECK(o.rumble == Rumble::CameraOff);
    c.tick(pad(), w, view(), 2400);
    c.tick(padR(1, 0), w, view(), 2500);
    CHECK_EQ(c.target(), 110000001u);  // targets again
}

TEST(ctl_camera_zoom_steps_and_dead_zone) {
    Controller c(Config{});
    WorldState w = world();
    c.tick(pad(kPadR3), w, view(), 1000);
    c.tick(pad(), w, view(), 1050);
    int in = 0;
    for (uint32_t t = 1100; t <= 2100; t += 50) in += c.tick(padR(0, 1), w, view(), t).camera.zoomSteps;
    CHECK(in >= 4 && in <= 8);  // stick up: closer, a few wheel notches a second
    int out = 0;
    for (uint32_t t = 2150; t <= 3150; t += 50) out += c.tick(padR(0, -1), w, view(), t).camera.zoomSteps;
    CHECK(out <= -4);
    TickOutput o = c.tick(padR(0.15f, 0.1f), w, view(), 3200);  // a resting stick does nothing
    o = c.tick(padR(0.15f, 0.1f), w, view(), 3300);
    CHECK(o.camera.turnDeg == 0.0f && o.camera.zoomSteps == 0);
}

TEST(ctl_camera_toggle_leaves_a_walk_up_alone) {
    Controller c(Config{});
    WorldState w = slotWorld();
    addMob(w, 110000001, Cell{100, 107});  // 7 cells: Bash needs a walk up
    c.tick(pad(kPadX), w, view(), 1000);
    CHECK(c.approaching());
    c.tick(pad(kPadX | kPadR3), w, view(), 1100);  // R3 while X is held: only the camera changes
    CHECK(c.approaching());
    CHECK(c.cameraMode());
}

TEST(ctl_back_to_targets_waits_for_the_stick_to_come_back) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{105, 100});
    c.tick(padR(1, 0, kPadR3), w, view(), 1000);  // clicked the stick while pushing it: camera
    c.tick(padR(1, 0), w, view(), 1100);
    c.tick(padR(1, 0, kPadR3), w, view(), 1200);  // and back
    c.tick(padR(1, 0), w, view(), 1300);
    CHECK_EQ(c.target(), 0u);  // no pick until the stick comes back
    c.tick(pad(), w, view(), 1400);
    c.tick(padR(1, 0), w, view(), 1500);
    CHECK_EQ(c.target(), 110000001u);
}

TEST(ctl_mark_each_monster_at_most_once_a_second) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{105, 100});  // east
    addMob(w, 110000002, Cell{100, 106});  // north
    CHECK_EQ(c.tick(padR(1, 0), w, view(), 1000).mark, 110000001u);
    CHECK_EQ(c.tick(padR(0, 1), w, view(), 1100).mark, 110000002u);
    TickOutput o = c.tick(padR(1, 0), w, view(), 1200);  // back to the first one
    CHECK_EQ(c.target(), 110000001u);
    CHECK_EQ(o.mark, 0u);  // its "!" is still showing
    c.tick(padR(0, 1), w, view(), 2050);
    o = c.tick(padR(1, 0), w, view(), 2100);
    CHECK_EQ(o.mark, 110000001u);
}

// --- camera ---

TEST(ctl_right_stick_follows_camera_turn) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{105, 100});  // east
    addMob(w, 110000002, Cell{100, 106});  // north
    PadState walkRight = pad();
    walkRight.lx = 1.0f;
    c.tick(walkRight, w, view(), 1000);       // the pad holds the walking point right of the centre
    c.onClientWalk(Cell{100, 107}, w, 1000);  // and the client walks north: the camera is turned
    CHECK(std::fabs(c.camera().radians() - kPi / 2) < 1e-6);
    c.tick(pad(), w, view(), 1100);
    c.tick(padR(1, 0), w, view(), 1200);  // right on the screen is north on the map now
    CHECK_EQ(c.target(), 110000002u);
}

TEST(ctl_camera_learns_only_from_a_steady_walking_point) {
    Config cfg;
    cfg.press = PressMode::Center;
    Controller c(cfg);
    WorldState w = world();
    PadState p = pad();
    p.lx = 1.0f;
    c.tick(p, w, view(), 1000);  // the first frame presses in the centre
    c.onClientWalk(Cell{100, 107}, w, 1000);
    CHECK_EQ(c.camera().samples(), 0u);
    c.tick(p, w, view(), 1020);  // on the ring now; the client may still act on the old point for a moment
    c.onClientWalk(Cell{100, 107}, w, 1030);
    CHECK_EQ(c.camera().samples(), 0u);
    p.ly = 0.1f;  // a slight wobble keeps the point steady
    c.tick(p, w, view(), 1100);
    c.onClientWalk(Cell{100, 107}, w, 1170);
    CHECK_EQ(c.camera().samples(), 1u);
    p.lx = 0;
    p.ly = 1.0f;  // turned the stick up
    c.tick(p, w, view(), 1200);
    c.onClientWalk(Cell{93, 100}, w, 1250);
    CHECK_EQ(c.camera().samples(), 1u);
    c.tick(pad(), w, view(), 1400);  // stopped: walks the player clicks with the mouse teach nothing
    c.onClientWalk(Cell{93, 100}, w, 1450);
    CHECK_EQ(c.camera().samples(), 1u);
}

// --- layouts from the menu ---

namespace {

size_t bindIndex(uint16_t button) {
    for (size_t i = 0; i < kBindableButtons.size(); ++i)
        if (kBindableButtons[i] == button) return i;
    return 0;
}

}  // namespace

TEST(ctl_custom_bindings) {
    Controller c(Config{});
    WorldState w = slotWorld();
    addMob(w, 110000001, Cell{102, 100});
    Bindings b = defaultBindings();
    b[bindIndex(kPadX)] = Action{Action::Kind::Attack, 0};
    b[bindIndex(kPadA)] = Action{Action::Kind::Slot, 1};  // F2: Heal
    c.setBindings(b);
    TickOutput o = c.tick(pad(kPadA), w, view(), 1000);
    CHECK_EQ(o.packets.size(), 1u);
    CHECK(pid(pkt(o, 0)) == 0x0072 && rd16(pkt(o, 0).data(), 10) == 28);
    CHECK(!c.attacking());
    c.tick(pad(), w, view(), 1100);
    o = c.tick(pad(kPadX), w, view(), 1200);
    CHECK(c.attacking());
    CHECK_EQ(c.target(), 110000001u);
    CHECK_EQ(pid(pkt(o, 0)), 0x0190);
}

TEST(ctl_unbound_button_does_nothing) {
    Controller c(Config{});
    WorldState w = slotWorld();
    addMob(w, 110000001, Cell{102, 100});
    Bindings b = defaultBindings();
    b[bindIndex(kPadA)] = Action{};
    c.setBindings(b);
    TickOutput o = c.tick(pad(kPadA), w, view(), 1000);
    CHECK(o.packets.empty());
    CHECK(o.rumble == Rumble::None);
    CHECK(!c.attacking());
}

TEST(ctl_held_attack_follows_its_button) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 100});
    addMob(w, 110000002, Cell{104, 100});
    Bindings b = defaultBindings();
    b[bindIndex(kPadA)] = Action{};
    b[bindIndex(kPadY)] = Action{Action::Kind::Attack, 0};
    c.setBindings(b);
    c.tick(pad(kPadY), w, view(), 1000);
    c.tick(pad(kPadY), w, view(), 1100);
    w.apply(EvVanish{110000001, 1}, 1200);
    c.tick(pad(kPadY), w, view(), 1400);
    CHECK_EQ(c.target(), 110000002u);  // held Y moves on like a held A did
}

TEST(ctl_slot_from_the_second_row) {
    Controller c(Config{});
    WorldState w = slotWorld();
    w.setHotkey(10, Hotkey{1, 28, 5});  // row 2, F2: Heal
    Bindings b = defaultBindings();
    b[bindIndex(kPadX)] = Action{Action::Kind::Slot, 10};
    c.setBindings(b);
    TickOutput o = c.tick(pad(kPadX), w, view(), 1000);
    CHECK_EQ(o.packets.size(), 1u);
    CHECK(rd16(pkt(o, 0).data(), 10) == 28);
}

TEST(ctl_paused_for_the_menu) {
    Controller c(Config{});
    WorldState w = slotWorld();
    addMob(w, 110000001, Cell{102, 100});
    PadState p = pad();
    p.lx = 1.0f;
    c.tick(p, w, view(), 1000);  // walking
    ViewInfo paused = view();
    paused.paused = true;
    TickOutput o = c.tick(p, w, paused, 1100);  // the menu opened: stop
    CHECK(!o.mouse.active);
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x00a7);
    o = c.tick(pad(kPadA | kPadX), w, paused, 1200);  // menu navigation: nothing for the game
    CHECK(o.packets.empty());
    CHECK_EQ(c.target(), 0u);
    o = c.tick(pad(kPadA | kPadX), w, view(), 1300);  // closed with A still held: not a new press
    CHECK(o.packets.empty());
    CHECK_EQ(c.target(), 0u);
    c.tick(pad(), w, view(), 1400);
    o = c.tick(pad(kPadA), w, view(), 1500);  // a real press
    CHECK_EQ(c.target(), 110000001u);
}

TEST(ctl_menu_stops_a_walk_up_and_an_attack) {
    Controller c(Config{});
    WorldState w = slotWorld();
    addMob(w, 110000001, Cell{102, 100});
    addMob(w, 110000002, Cell{112, 100});
    c.tick(pad(kPadA), w, view(), 1000);  // attacking the near one
    c.tick(pad(), w, view(), 1100);
    ViewInfo paused = view();
    paused.paused = true;
    TickOutput o = c.tick(pad(), w, paused, 1200);  // the menu opens
    CHECK(!c.attacking());
    bool stopAttack = false;
    for (const Bytes& b : o.packets) stopAttack = stopAttack || pid(b) == 0x0118;
    CHECK(stopAttack);
    CHECK(c.tick(pad(), w, paused, 1300).packets.empty());  // only once
    Controller c2(Config{});
    WorldState w2 = slotWorld();
    addMob(w2, 110000002, Cell{112, 100});
    c2.tick(pad(kPadUp), w2, view(), 1000);  // Fire Bolt out of range: walking up
    CHECK(c2.approaching());
    w2.apply(EvSelfWalk{Cell{100, 100}, Cell{103, 100}}, 1050);
    o = c2.tick(pad(), w2, paused, 1100);
    CHECK(!c2.approaching());
    bool stop = false;
    for (const Bytes& b : o.packets) stop = stop || pid(b) == 0x00a7;
    CHECK(stop);
}

// --- NPCs (0.7) ---

namespace {

ViewInfo dialogView(NpcDialog d) {
    ViewInfo v = view();
    v.dialog = d;
    return v;
}

WorldState npcWorld() {
    WorldState w = world();
    w.apply(EvActor{110000101, 86, 0, 200, Cell{103, 100}, Cell{103, 100}}, 0);  // a town NPC, 3 cells east
    w.apply(EvActor{110000102, 86, 0, 200, Cell{90, 100}, Cell{90, 100}}, 0);    // another, 10 cells west
    w.apply(EvActor{110000103, 111, 0, 200, Cell{101, 100}, Cell{101, 100}}, 0);  // an invisible one
    addMob(w, 110000001, Cell{100, 101});
    return w;
}

}  // namespace

TEST(ctl_talk_clicks_the_nearest_npc_or_the_one_the_stick_points_at) {
    Controller c(Config{});
    WorldState w = npcWorld();
    TickOutput o = c.tick(pad(kPadDown), w, view(), 1000);
    CHECK_EQ(o.packets.size(), 1u);
    CHECK_EQ(pid(pkt(o, 0)), 0x0090);
    CHECK_EQ(rd32(pkt(o, 0).data(), 2), 110000101u);
    CHECK_EQ(int(pkt(o, 0)[6]), 1);
    c.tick(pad(), w, view(), 1100);
    o = c.tick(padR(-1, 0, kPadDown), w, view(), 1200);  // the right stick points west
    CHECK_EQ(rd32(pkt(o, 0).data(), 2), 110000102u);
    WorldState empty = world();
    c.tick(pad(), empty, view(), 1300);
    o = c.tick(pad(kPadDown), empty, view(), 1400);
    CHECK(o.packets.empty() && o.rumble == Rumble::Denied);
}

TEST(ctl_npc_window_takes_the_buttons) {
    Controller c(Config{});
    WorldState w = npcWorld();
    PadState p = pad(kPadA);
    p.lx = 1.0f;  // the stick pushed too: the character stays
    TickOutput o = c.tick(p, w, dialogView(NpcDialog::Next), 1000);
    CHECK(!o.mouse.active && o.packets.empty() && !c.attacking());
    CHECK(o.dialog.size() == 1 && o.dialog[0] == DialogCommand::Next);
    // 3.0.18-beta.79 (the owner: «на геймпаде в диалогах не работает B, чтобы закрывать диалог»): B closes it, as Esc
    o = c.tick(pad(kPadB), w, dialogView(NpcDialog::Next), 1100);
    CHECK(o.dialog.size() == 1 && o.dialog[0] == DialogCommand::Close);
    o = c.tick(pad(kPadA), w, dialogView(NpcDialog::Close), 1200);
    CHECK(o.dialog.size() == 1 && o.dialog[0] == DialogCommand::Close);
    o = c.tick(pad(kPadA), w, view(), 1300);  // closed, A still held: no attack until pressed again
    CHECK(o.packets.empty() && !c.attacking());
}

TEST(ctl_npc_menu_moves_with_repeat_and_answers) {
    Controller c(Config{});
    WorldState w = npcWorld();
    const ViewInfo menu = dialogView(NpcDialog::Menu);
    TickOutput o = c.tick(pad(kPadDown), w, menu, 1000);
    CHECK(o.dialog.size() == 1 && o.dialog[0] == DialogCommand::MenuDown);
    CHECK(c.tick(pad(kPadDown), w, menu, 1200).dialog.empty());  // held: the first repeat after 400 ms
    CHECK(c.tick(pad(kPadDown), w, menu, 1400).dialog.size() == 1);
    CHECK(c.tick(pad(kPadDown), w, menu, 1520).dialog.size() == 1);
    o = c.tick(pad(kPadUp), w, menu, 1600);
    CHECK(o.dialog.size() == 1 && o.dialog[0] == DialogCommand::MenuUp);
    o = c.tick(pad(kPadA), w, menu, 1700);
    CHECK(o.dialog.size() == 1 && o.dialog[0] == DialogCommand::MenuOk);
    c.tick(pad(), w, menu, 1800);
    o = c.tick(pad(kPadB), w, menu, 1900);
    CHECK(o.dialog.size() == 1 && o.dialog[0] == DialogCommand::MenuCancel);
}

TEST(ctl_npc_number_by_its_digits) {  // 3.0.11-beta.258 (was by 1 / 10 / 100)
    Controller c(Config{});
    WorldState w = npcWorld();
    const ViewInfo num = dialogView(NpcDialog::Number);
    CHECK(!c.tick(pad(kPadDown), w, num, 1000).number);  // not below 0
    c.tick(pad(), w, num, 1050);
    CHECK(c.tick(pad(kPadUp), w, num, 1100).number == std::optional<int>(1));
    c.tick(pad(), w, num, 1150);
    c.tick(pad(kPadLeft), w, num, 1200);  // the tens
    c.tick(pad(), w, num, 1250);
    c.tick(pad(kPadLeft), w, num, 1300);  // the hundreds
    CHECK_EQ(c.numberPlace(), 100);
    c.tick(pad(), w, num, 1350);
    CHECK(c.tick(pad(kPadUp), w, num, 1400).number == std::optional<int>(101));
    c.tick(pad(), w, num, 1450);
    c.tick(pad(kPadRight), w, num, 1500);  // the tens
    c.tick(pad(), w, num, 1550);
    CHECK(c.tick(pad(kPadUp), w, num, 1600).number == std::optional<int>(111));
    TickOutput o = c.tick(pad(kPadA), w, num, 1700);
    CHECK(o.dialog.size() == 1 && o.dialog[0] == DialogCommand::NumberOk);
    c.tick(pad(), w, view(), 1800);  // a new number field starts from the client's 0 again, the units
    CHECK(c.tick(pad(kPadRB), w, num, 1900).number == std::optional<int>(111));  // RB: the last one
    CHECK_EQ(c.numberPlace(), 1);
    c.tick(pad(), w, num, 1950);
    CHECK(c.tick(pad(kPadLB), w, num, 2000).number == std::optional<int>(0));    // LB: 0
}

// 3.0.18-beta.79 (the owner): a press closes it now (it took B held 1 s) - held on, it closes once
TEST(ctl_npc_window_without_a_button_closes_with_b_held) {
    Controller c(Config{});
    WorldState w = npcWorld();
    const ViewInfo waiting = dialogView(NpcDialog::Waiting);
    TickOutput o = c.tick(pad(kPadB), w, waiting, 1000);
    CHECK(o.dialog.size() == 1 && o.dialog[0] == DialogCommand::Close);
    CHECK(c.tick(pad(kPadB), w, waiting, 1500).dialog.empty());
    CHECK(c.tick(pad(kPadB), w, waiting, 2000).dialog.empty());
    CHECK(c.tick(pad(kPadB), w, waiting, 3100).dialog.empty());  // once
}

TEST(ctl_choice_hint_names_the_buttons) {  // 3.0.11-beta.85
    CHECK(choiceHint(kPadY, Lang::Uk) == "↑ ↓: кому  ·  A: застосувати  ·  Y: на себе  ·  B: скасувати");
    useSonyLabels(true);
    CHECK(choiceHint(kPadY, Lang::En) == "↑ ↓: whom  ·  Cross: cast  ·  Triangle: on yourself  ·  Circle: cancel");
    useSonyLabels(false);
    Controller c(Config{});
    WorldState w = partyWorld();
    c.setFriends({kMate});
    CHECK_EQ(c.choosingButton(), 0);
    c.tick(pad(kPadY), w, view(), 1000);
    CHECK_EQ(c.choosingButton(), kPadY);
}

// 3.0.11-beta.92 (the concept's stage 6): the hints as parts - the buttons apart from their words, for the interface's
// own hint bar to draw them as the controller's glyphs
TEST(ctl_hint_parts) {
    std::vector<HintPart> p = npcHintParts(NpcDialog::Menu, Lang::Uk);
    CHECK_EQ(p.size(), size_t(3));
    CHECK(p[0].buttons == std::vector<uint16_t>({kPadUp, kPadDown}) && p[0].words == "вибір");
    CHECK(p[1].buttons == std::vector<uint16_t>({kPadA}) && p[1].words == "OK");
    CHECK(p[2].buttons == std::vector<uint16_t>({kPadB}) && p[2].words == "скасувати");
    p = npcHintParts(NpcDialog::Waiting, Lang::Uk);
    CHECK(p.size() == 2 && p[0].buttons.empty() && p[0].words == "NPC говорить");
    CHECK(p[1].buttons == std::vector<uint16_t>({kPadB}) && p[1].words == "закрити");  // 3.0.18-beta.79: a press
    p = npcHintParts(NpcDialog::Number, Lang::En, 100);  // 3.0.11-beta.258: by the digits
    CHECK(p.size() == 6 && p[0].buttons == std::vector<uint16_t>({kPadLeft, kPadRight}) && p[0].words == "digit");
    CHECK(p[5].buttons == std::vector<uint16_t>({kPadB}) && p[5].words == "close");  // 3.0.18-beta.79
    CHECK(p[1].buttons == std::vector<uint16_t>({kPadUp, kPadDown}) && p[1].words == "±100");
    CHECK(p[3].buttons == std::vector<uint16_t>({kPadRB}) && p[3].words == "last");
    p = choiceHintParts(kPadY, Lang::Uk);
    CHECK(p.size() == 4 && p[2].buttons == std::vector<uint16_t>({kPadY}) && p[2].words == "на себе");
    CHECK(npcHintParts(NpcDialog::None, Lang::En).empty());
}

// 3.0.11-beta.179 (the login concept: the pad on the login screen): the hint line of each of its looks - «Полиця»
// (← → the card, A plays, X another account, Y its menu, B leaves), the card's menu, the card, «Продовжити», the
// question before leaving the game
TEST(ctl_login_hint_parts) {
    std::vector<HintPart> p = loginHintParts(LoginHint::Shelf, Lang::Uk);
    CHECK_EQ(p.size(), size_t(5));
    CHECK(p[0].buttons == std::vector<uint16_t>({kPadLeft, kPadRight}) && p[0].words == "картка");
    CHECK(p[1].buttons == std::vector<uint16_t>({kPadA}) && p[1].words == "грати");
    CHECK(p[2].buttons == std::vector<uint16_t>({kPadX}) && p[2].words == "інший акаунт");
    CHECK(p[3].buttons == std::vector<uint16_t>({kPadY}) && p[3].words == "меню");
    CHECK(p[4].buttons == std::vector<uint16_t>({kPadB}) && p[4].words == "вийти");
    p = loginHintParts(LoginHint::ExitAsk, Lang::En);
    CHECK(p.size() == 2 && p[0].buttons == std::vector<uint16_t>({kPadB}) &&
          p[1].buttons == std::vector<uint16_t>({kPadA}));
    CHECK(loginHintParts(LoginHint::Continue, Lang::Ru).size() == 4);
    CHECK(loginHintParts(LoginHint::None, Lang::En).empty() && loginHint(LoginHint::None, Lang::En).empty());
    CHECK(loginHint(LoginHint::Card, Lang::En).find("log in") != std::string::npos);
}

TEST(ctl_npc_hint_names_the_buttons) {
    CHECK(npcHint(NpcDialog::None, Lang::En).empty());
    CHECK(npcHint(NpcDialog::Next, Lang::En) == "A: next  ·  B: close");  // 3.0.18-beta.79
    CHECK(npcHint(NpcDialog::Menu, Lang::Ru) == "↑ ↓: выбор  ·  A: OK  ·  B: отмена");
    useSonyLabels(true);
    CHECK(npcHint(NpcDialog::Close, Lang::Uk) == "Cross / Circle: закрити");
    CHECK(npcHint(NpcDialog::Number, Lang::En).find("R1: last") != std::string::npos);
    useSonyLabels(false);
}

// --- 3.0.11-beta.145: ground skills - a tap places, a hold aims (the concept «маг, прист и хант на геймпаде») ---

namespace {
WorldState fireWallWorld() {  // X: Fire Wall instead of Bash
    WorldState w = slotWorld();
    w.setHotkey(0, Hotkey{1, 18, 10});
    w.apply(EvSkills{{SkillInfo{5, 1, 10, 1}, SkillInfo{28, 16, 5, 9}, SkillInfo{12, 2, 10, 9},
                      SkillInfo{21, 2, 5, 9}, SkillInfo{19, 1, 10, 9}, SkillInfo{117, 2, 5, 3},
                      SkillInfo{2, 0, 10, 0}, SkillInfo{18, 2, 10, 9}}},
            0);
    return w;
}
bool castAt(const TickOutput& o, uint16_t skill, int x, int y) {
    return o.packets.size() == 1 && pid(pkt(o, 0)) == 0x0113 && rd16(pkt(o, 0).data(), 9) == skill &&
           rd16(pkt(o, 0).data(), 12) == x && rd16(pkt(o, 0).data(), 20) == y;
}
}  // namespace

// A tap: nothing at the press (it may become an aim), the wall by the press's rule at the release
TEST(ctl_ground_tap_casts_on_release) {
    Controller c(Config{});
    WorldState w = fireWallWorld();
    addMob(w, 110000001, Cell{106, 100});
    CHECK(c.tick(pad(kPadX), w, view(), 1000).packets.empty());
    CHECK(castAt(c.tick(pad(), w, view(), 1100), 18, 102, 100));
    CHECK(!c.aimView().has_value());
}

// Held 0.25 s: the aim - from the press's own cell, the character standing, either stick leaning it (the left one
// here, the thumb free of the buttons), the release casts where it is; nothing repeats meanwhile
TEST(ctl_ground_hold_aims_with_either_stick) {
    Controller c(Config{});
    WorldState w = fireWallWorld();
    addMob(w, 110000001, Cell{106, 100});
    c.tick(pad(kPadX), w, view(), 1000);
    TickOutput o = c.tick(pad(kPadX), w, view(), 1300);
    CHECK(o.packets.empty() && c.aimView().has_value());
    if (c.aimView()) CHECK(c.aimView()->cell == (Cell{102, 100}) && c.aimView()->skill == 18);
    PadState lean = pad(kPadX);
    lean.lx = 0.0f;
    lean.ly = 1.0f;  // up: north on the map, the camera not turned
    o = c.tick(lean, w, view(), 1320);
    CHECK(o.packets.empty() && !o.mouse.active && !c.walking());  // the character stands
    if (c.aimView()) CHECK(c.aimView()->cell == (Cell{100, 104}));
    PadState right = pad(kPadX);
    right.rx = 1.0f;  // the right stick too
    c.tick(right, w, view(), 1340);
    if (c.aimView()) CHECK(c.aimView()->cell == (Cell{104, 100}));
    CHECK(c.tick(pad(kPadX), w, view(), 2000).packets.empty());  // still held: no repeat
    CHECK(castAt(c.tick(pad(), w, view(), 2100), 18, 104, 100));
    CHECK(!c.aimView().has_value());
}

// A stick pressed (or B, when the skill is not on B) cancels the aim: nothing at the release
TEST(ctl_ground_aim_cancelled_by_a_stick_click) {
    Controller c(Config{});
    WorldState w = fireWallWorld();
    c.tick(pad(kPadX), w, view(), 1000);
    c.tick(pad(kPadX), w, view(), 1300);
    CHECK(c.aimView().has_value());
    c.tick(pad(kPadX | kPadR3), w, view(), 1350);
    CHECK(!c.aimView().has_value());
    CHECK(c.tick(pad(), w, view(), 1400).packets.empty());
    c.tick(pad(kPadX), w, view(), 2000);
    c.tick(pad(kPadX), w, view(), 2300);
    c.tick(pad(kPadX | kPadB), w, view(), 2350);  // B: Safety Wall's button, not the held one - cancels
    CHECK(!c.aimView().has_value());
    CHECK(c.tick(pad(), w, view(), 2400).packets.empty());
}

// 3.0.11-beta.145: the line while a ground skill is aimed - the sticks' words, the D-pad's arrows, the skill's own
// button to let go, the sticks pressed to cancel - as the interface's hint bar draws it
TEST(ctl_ground_aim_hint_line) {
    const std::vector<HintPart> parts = aimHintParts(kPadX, Lang::Uk);
    CHECK_EQ(parts.size(), size_t(4));
    if (parts.size() == 4) {
        CHECK(parts[0].before == "стіки" && parts[0].words == "куди" && parts[0].buttons.empty());
        CHECK((parts[1].buttons == std::vector<uint16_t>{kPadUp, kPadDown, kPadLeft, kPadRight}));
        CHECK(parts[2].before == "відпустіть" && parts[2].buttons == std::vector<uint16_t>{kPadX});
        CHECK((parts[3].buttons == std::vector<uint16_t>{kPadL3, kPadR3}) && parts[3].words == "скасувати");
    }
    CHECK(aimHint(kPadX, Lang::En).find("let go") != std::string::npos);
}

// 3.0.11-beta.215 (the owner: «когда атакую моба с геймпада, отбегаю то активный моб переключается на ближайшего,
// получается что атакую соседнего»): the time the player walks with the stick is no time the attack went without hits -
// the monster under attack is not given up on (nor shunned 10 s): the next A goes on with it
TEST(ctl_walking_away_keeps_the_target) {
    Controller c(Config{});  // give up after 4 s without hits
    WorldState w = world();
    addMob(w, 110000001, Cell{101, 100});  // the one fought
    addMob(w, 110000002, Cell{95, 100});
    c.tick(pad(kPadA), w, view(), 1000);
    CHECK_EQ(c.target(), 110000001u);
    c.tick(pad(), w, view(), 1100);
    PadState away = pad();
    away.ly = -1.0f;
    for (uint32_t t = 1500; t <= 6500; t += 500) c.tick(away, w, view(), t);  // five seconds walking off
    CHECK_EQ(c.target(), 110000001u);
    w.apply(EvSetPos{kSelf, Cell{96, 100}}, 6800);  // now by the other one: it is the nearest
    c.tick(pad(), w, view(), 7000);
    CHECK_EQ(c.target(), 110000001u);
    TickOutput o = c.tick(pad(kPadA), w, view(), 7600);
    CHECK_EQ(c.target(), 110000001u);
    bool attacked = false;
    for (size_t i = 0; i < o.packets.size(); ++i)
        if (pid(pkt(o, i)) == 0x0190 && rd32(pkt(o, i).data(), 5) == 110000001u) attacked = true;
    CHECK(attacked);
}

// 3.0.11-beta.215: a skill thrown at the monster is fighting it too - after a stick walk A goes on with that one
TEST(ctl_walking_away_after_a_skill_keeps_the_target) {
    Controller c(Config{});
    WorldState w = slotWorld();
    addMob(w, 110000001, Cell{103, 100});  // within Fire Bolt's 9 cells
    addMob(w, 110000002, Cell{95, 100});
    TickOutput o = c.tick(pad(kPadUp), w, view(), 1000);  // F7: Fire Bolt at the nearest
    CHECK_EQ(c.target(), 110000001u);
    CHECK(o.packets.size() == 1u && pid(pkt(o, 0)) == 0x0072);
    c.tick(pad(), w, view(), 1100);
    PadState away = pad();
    away.ly = -1.0f;
    for (uint32_t t = 1500; t <= 2500; t += 500) c.tick(away, w, view(), t);
    w.apply(EvSetPos{kSelf, Cell{96, 100}}, 2800);  // now by the other one
    c.tick(pad(), w, view(), 3000);
    o = c.tick(pad(kPadA), w, view(), 3600);
    CHECK_EQ(c.target(), 110000001u);
}

// 3.0.11-beta.215: with the camera turned (looking east) the right stick pushed up points east on the map - the look
// read from the game's view, not the walk samples (none come while the stick walks without the mouse)
TEST(ctl_right_stick_follows_the_cameras_look) {
    Controller c(Config{});
    c.setDirectWalk(true);
    c.setLook(1, 0);  // the camera looks east: screen up is east
    WorldState w = world();  // we stand at (100, 100)
    addMob(w, 110000001, Cell{100, 106});  // north
    addMob(w, 110000002, Cell{106, 100});  // east
    c.tick(padR(0, 1), w, view(), 1000);
    CHECK_EQ(c.target(), 110000002u);
}

TEST(ctl_logs_where_the_right_stick_turns_from) {
    Controller c(Config{});
    WorldState w = world();
    c.setLook(1, 0);
    addMob(w, 110000002, Cell{106, 100});
    TickOutput o = c.tick(padR(0, 1), w, view(), 1000);
    bool by = false, picked = false;
    for (const std::string& n : o.notes) {
        by = by || n == "camera: the right stick turns by the game's view (-90 degrees)";
        picked = picked || n == "right stick: picked 110000002 pointing east 1.00 north 0.00 on the map";
    }
    CHECK(by);
    CHECK(picked);
    c.clearLook();
    o = c.tick(pad(), w, view(), 1100);
    by = false;
    for (const std::string& n : o.notes) by = by || n.rfind("camera: the right stick turns by what the walks", 0) == 0;
    CHECK(by);
}

// 3.0.11-beta.219 (R-4DDZ4R: «якщо стіком вибрати моба дальшого то б'є його, але потім ще й б'є ближчого іноді»): an
// archer kills the picked one with a shot 60 ms after the press, A still down - a tap is no hold: the next monster only
// for A held 400 ms and longer
TEST(ctl_quick_kill_under_a_tap_takes_no_next) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{108, 100});  // the far one, picked
    addMob(w, 110000002, Cell{100, 102});  // the near one, north
    c.tick(padR(1, 0), w, view(), 900);
    c.tick(pad(), w, view(), 950);
    CHECK_EQ(c.target(), 110000001u);
    c.tick(pad(kPadA), w, view(), 1000);
    w.apply(EvVanish{110000001, 1}, 1050);  // one shot
    c.tick(pad(kPadA), w, view(), 1060);
    c.tick(pad(kPadA), w, view(), 1150);
    c.tick(pad(), w, view(), 1200);  // let go
    c.tick(pad(), w, view(), 1400);
    CHECK_EQ(c.target(), 0u);
    CHECK(!c.attacking());
}

TEST(ctl_quick_kill_under_a_hold_goes_on) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{108, 100});
    addMob(w, 110000002, Cell{100, 102});
    c.tick(padR(1, 0), w, view(), 900);
    c.tick(pad(), w, view(), 950);
    c.tick(pad(kPadA), w, view(), 1000);
    w.apply(EvVanish{110000001, 1}, 1050);
    c.tick(pad(kPadA), w, view(), 1060);
    CHECK_EQ(c.target(), 0u);  // not yet: maybe a tap
    c.tick(pad(kPadA), w, view(), 1400);  // held on: the next
    CHECK_EQ(c.target(), 110000002u);
}

// 3.0.11-beta.252 (R-3T958C «с геймпада перестал атаковать стрелами»): a monster beyond the bow's reach - the game
// walks the character up (the server's 0x0139); more presses on it leave that walk alone instead of asking again
TEST(ctl_presses_leave_the_walk_up_to_the_target_alone) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{112, 100});  // 12 cells: past a bow
    TickOutput o = c.tick(pad(kPadA), w, view(), 1000);
    CHECK_EQ(o.packets.size(), 1u);  // asked
    c.tick(pad(), w, view(), 1050);
    w.apply(EvSelfWalk{Cell{100, 100}, Cell{105, 100}}, 1100);  // the game walks it up
    o = c.tick(pad(kPadA), w, view(), 1500);
    CHECK(o.packets.empty());  // not asked again: the walk goes on
    c.tick(pad(), w, view(), 1550);
    w.apply(EvSetPos{w.selfId(), Cell{105, 100}}, 2400);  // there, standing
    o = c.tick(pad(kPadA), w, view(), 2500);
    CHECK_EQ(o.packets.size(), 1u);  // standing: asked again
}

// 3.0.11-beta.253 (the owner: «теряется выбраный моб когда я от него убегаю»): running ahead of the monster being
// fought keeps it - 18 cells behind is still the one A goes for, not a nearer newcomer
TEST(ctl_kiting_keeps_the_fought_monster) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{105, 100});
    c.tick(pad(kPadA), w, view(), 1000);
    c.tick(pad(), w, view(), 1100);
    CHECK_EQ(c.target(), 110000001u);
    w.apply(EvSetPos{110000001, Cell{118, 100}}, 1200);  // left behind while running
    addMob(w, 110000002, Cell{96, 100});                 // another one near
    c.tick(pad(), w, view(), 1300);
    c.tick(pad(kPadA), w, view(), 1400);
    CHECK_EQ(c.target(), 110000001u);
}

// 3.0.11-beta.254 (the owner: «на консоле нажимаю кнопки, и на панельке с кнопками они не подсвечиваются»): a button
// that uses a slot names it for the hotbar to light its cell; an empty one names none
TEST(ctl_slot_press_names_its_slot) {
    Controller c(Config{});
    WorldState w = slotWorld();  // X: Bash
    addMob(w, 110000001, Cell{101, 100});
    TickOutput o = c.tick(pad(kPadX), w, view(), 1000);
    CHECK(o.slotUsed >= 0);
    c.tick(pad(), w, view(), 1100);
    o = c.tick(pad(), w, view(), 1200);
    CHECK_EQ(o.slotUsed, -1);
}

// 3.0.27-beta.86 (F209): the answers are one column - left and right are nothing there (3.0.11-beta.255 had two); on
// a page the D-pad goes through its words, held - on and on; the window without a button (the NPC still talks) too
TEST(ctl_npc_one_column_and_the_page) {
    Controller c(Config{});
    WorldState w = npcWorld();
    const ViewInfo menu = dialogView(NpcDialog::Menu);
    CHECK(c.tick(pad(kPadRight), w, menu, 1000).dialog.empty());
    c.tick(pad(), w, menu, 1050);
    CHECK(c.tick(pad(kPadLeft), w, menu, 1100).dialog.empty());
    uint32_t at = 2000;
    for (const NpcDialog d : {NpcDialog::Next, NpcDialog::Close, NpcDialog::Waiting}) {
        const ViewInfo page = dialogView(d);
        c.tick(pad(), w, page, at);
        TickOutput o = c.tick(pad(kPadDown), w, page, at + 50);
        CHECK(o.dialog.size() == 1 && o.dialog[0] == DialogCommand::TextDown);
        CHECK(c.tick(pad(kPadDown), w, page, at + 100).dialog.empty());
        o = c.tick(pad(kPadDown), w, page, at + 1000);
        CHECK(o.dialog.size() == 1 && o.dialog[0] == DialogCommand::TextDown);
        c.tick(pad(), w, page, at + 1050);
        o = c.tick(pad(kPadUp), w, page, at + 1100);
        CHECK(o.dialog.size() == 1 && o.dialog[0] == DialogCommand::TextUp);
        at += 2000;
    }
}

// 3.0.11-beta.255 (the NPC concept, stage 1): LB / RB a page
TEST(ctl_npc_menu_pages) {
    Controller c(Config{});
    WorldState w = npcWorld();
    const ViewInfo menu = dialogView(NpcDialog::Menu);
    c.tick(pad(), w, menu, 1150);
    TickOutput o;
    o = c.tick(pad(kPadRB), w, menu, 1200);
    CHECK(o.dialog.size() == 1 && o.dialog[0] == DialogCommand::MenuPageDown);
    c.tick(pad(), w, menu, 1250);
    o = c.tick(pad(kPadLB), w, menu, 1300);
    CHECK(o.dialog.size() == 1 && o.dialog[0] == DialogCommand::MenuPageUp);
}

// 3.0.11-beta.256 (the NPC concept, stage 2): the tag over the NPC the Talk button takes - the nearest, or the one the
// right stick pointed at; none in a fight
TEST(ctl_npc_tag_nearest_pointed_and_hidden_in_a_fight) {
    Controller c(Config{});
    WorldState w = npcWorld();
    CHECK_EQ(c.npcTag(w, 1000), 110000101u);  // the nearest (3 cells east)
    c.tick(padR(-1, 0), w, view(), 1000);       // pointed west
    c.tick(pad(), w, view(), 1100);
    CHECK_EQ(c.npcTag(w, 1200), 110000102u);  // kept after the stick let go
    TickOutput o = c.tick(pad(kPadDown), w, view(), 1300);  // Talk: the tagged one
    CHECK(!o.packets.empty() && rd32(pkt(o, o.packets.size() - 1).data(), 2) == 110000102u);
    c.tick(pad(), w, view(), 1350);
    c.tick(pad(kPadA), w, view(), 1400);  // a fight
    CHECK_EQ(c.npcTag(w, 1500), 0u);
}

// 3.0.11-beta.257 (the NPC concept, stage 3: «ограничивать»): an NPC up to kNpcReach (20 cells, the screen) talked to
// from where the character stands - the server takes clicks up to area_size 50; past it none
TEST(ctl_talk_reaches_an_npc_across_the_screen) {
    Controller c(Config{});
    WorldState w = world();
    w.apply(EvActor{110000201, 86, 0, 200, Cell{118, 100}, Cell{118, 100}}, 0);  // 18 cells east
    TickOutput o = c.tick(pad(kPadDown), w, view(), 1000);
    CHECK(!o.packets.empty() && rd32(pkt(o, o.packets.size() - 1).data(), 2) == 110000201u);
    c.tick(pad(), w, view(), 1100);
    WorldState far = world();
    far.apply(EvActor{110000202, 86, 0, 200, Cell{125, 100}, Cell{125, 100}}, 0);  // 25: off the screen
    o = c.tick(pad(kPadDown), far, view(), 1200);
    CHECK(o.rumble == Rumble::Denied);
}

// 3.0.11-beta.259 (the NPC concept, stage 5): A held in the talk pages «Далі» on; never a menu's OK, a number's OK or
// «Закрити»; an A held from before the window pages nothing
TEST(ctl_npc_held_a_pages_on_to_a_decision) {
    Controller c(Config{});
    WorldState w = npcWorld();
    const ViewInfo next = dialogView(NpcDialog::Next);
    TickOutput o = c.tick(pad(kPadA), w, next, 1000);
    CHECK(o.dialog.size() == 1 && o.dialog[0] == DialogCommand::Next);  // the press
    CHECK(c.tick(pad(kPadA), w, next, 1300).dialog.empty());            // held, not yet
    o = c.tick(pad(kPadA), w, next, 1550);
    CHECK(o.dialog.size() == 1 && o.dialog[0] == DialogCommand::Next);  // paging on
    CHECK(c.tick(pad(kPadA), w, next, 1600).dialog.empty());            // one every 150 ms
    CHECK(c.tick(pad(kPadA), w, next, 1710).dialog.size() == 1u);
    CHECK(c.tick(pad(kPadA), w, dialogView(NpcDialog::Menu), 1900).dialog.empty());   // a menu: stops
    CHECK(c.tick(pad(kPadA), w, dialogView(NpcDialog::Close), 2100).dialog.empty());  // «Закрити»: stops
    Controller d(Config{});
    d.tick(pad(kPadA), w, view(), 3000);  // held before the window
    CHECK(d.tick(pad(kPadA), w, next, 3100).dialog.empty());
    CHECK(d.tick(pad(kPadA), w, next, 4000).dialog.empty());
}

// 3.0.13-beta.11 (pick 42 of «50 идей»: «чтобы второе окно бегало за тобой»): a player followed for good - with no pad
// and the window behind others, a walk to where the leader goes whenever it is more than a cell away, not again
// within kFollowAgainMs; a monster is not followed; a leader out of sight long enough ends it
TEST(ctl_follows_a_player_for_good) {
    Controller c(Config{});
    WorldState w = world();
    const uint32_t lead = 2000002, mob = 9000;
    w.apply(EvActor{lead, 4, 0, 150, Cell{105, 100}, Cell{105, 100}}, 0);
    addMob(w, mob, Cell{101, 101});
    CHECK(!c.follow(mob, w, 0));
    CHECK(c.follow(lead, w, 0));
    PadState none{};
    const ViewInfo behind{false, 800, 600};
    TickOutput o = c.tick(none, w, behind, 100);
    CHECK_EQ(o.packets.size(), 1u);
    CHECK(decodePos3(pkt(o, 0).data(), 5) == (Cell{105, 100}));
    o = c.tick(none, w, behind, 200);  // too soon again
    CHECK(o.packets.empty());
    w.apply(EvActor{lead, 4, 0, 150, Cell{105, 100}, Cell{112, 100}}, 300);  // the leader walks on
    o = c.tick(none, w, behind, 700);
    CHECK_EQ(o.packets.size(), 1u);
    CHECK(decodePos3(pkt(o, 0).data(), 5) == (Cell{112, 100}));
    c.stopFollow();
    CHECK(!c.following());
    CHECK(c.tick(none, w, behind, 5000).packets.empty());
}

// 3.0.18-beta.79: B closes an NPC window with no button and its number's field at once, as Esc does
TEST(ctl_npc_b_closes_a_waiting_window_and_a_number) {
    Controller c(Config{});
    WorldState w = npcWorld();
    TickOutput o = c.tick(pad(kPadB), w, dialogView(NpcDialog::Waiting), 1000);
    CHECK(o.dialog.size() == 1 && o.dialog[0] == DialogCommand::Close);
    c.tick(pad(), w, dialogView(NpcDialog::Number), 1100);
    o = c.tick(pad(kPadB), w, dialogView(NpcDialog::Number), 1200);
    CHECK(o.dialog.size() == 1 && o.dialog[0] == DialogCommand::Close);
}

// 3.0.18-beta.80: dead with the death window closed - the line names B
TEST(ctl_dead_hint_names_b) {
    CHECK(deadHint(Lang::Uk) == "B: повернутися на точку збереження");
    const std::vector<HintPart> p = deadHintParts(Lang::En);
    CHECK(p.size() == 1 && p[0].buttons == std::vector<uint16_t>({kPadB}));
}

// 3.0.18-beta.131 (the pad analysis, «делай все» - variant C): A with no target kept - an item within 2 cells
// taken first (after a kill its loot), else the nearest monster fought, else the NPC within reach talked to; one button
TEST(ctl_attack_button_takes_loot_or_talks_when_nothing_to_fight) {
    Controller c(Config{});
    WorldState w = world();
    w.apply(EvGroundItem{4243, 909, Cell{100, 101}}, 0);  // distance 1
    TickOutput o = c.tick(pad(kPadA), w, view(), 1000);
    CHECK_EQ(o.packets.size(), 1u);
    if (!o.packets.empty()) CHECK_EQ(pid(pkt(o, 0)), 0x00f5);
    c.tick(pad(), w, view(), 1100);
    Controller t(Config{});
    WorldState n = world();  // a town NPC 3 cells east, no monster
    n.apply(EvActor{110000101, 86, 0, 200, Cell{103, 100}, Cell{103, 100}}, 0);
    o = t.tick(pad(kPadA), n, view(), 1000);
    CHECK_EQ(o.packets.size(), 1u);
    if (!o.packets.empty()) CHECK_EQ(pid(pkt(o, 0)), 0x0090);  // the NPC clicked
    o = t.tick(pad(), n, view(), 1100);  // let go: nothing more sent (no attack)
    CHECK(o.packets.empty());
    Controller m(Config{});
    o = m.tick(pad(kPadA), npcWorld(), view(), 1000);  // a monster beside the NPC: fought, as before
    CHECK(m.attacking());
}

// 3.0.18-beta.132 (the pad analysis, variant A): a wheel's button held opens a ring of eight - wheel 1 the hotbar's
// second row F1-F8 -, the right stick points (the first at the top, clockwise), let go uses the one pointed at; the
// right stick picks no target meanwhile; let go pointing nowhere uses nothing
TEST(ctl_skill_wheel_picks_with_the_right_stick_and_uses_at_the_release) {
    WorldState w = slotWorld();
    EvHotkeys hk;
    hk.keys[11] = Hotkey{0, 501, 0};  // the second row's F3: Red Potion
    w.apply(hk, 0);
    w.apply(EvInventory{{InvEntry{2, 501, 15, false}}}, 0);
    addMob(w, 110000001, Cell{103, 100});
    Bindings b = defaultBindings();
    b[bindIndex(kPadX)] = Action{Action::Kind::Slot, 11};
    Controller direct(Config{});
    direct.setBindings(b);
    const TickOutput used = direct.tick(pad(kPadX), w, view(), 1000);  // the potion straight from a button
    CHECK_EQ(used.packets.size(), 1u);
    b[bindIndex(kPadLB)] = Action{Action::Kind::Wheel, 0};
    Controller c(Config{});
    c.setBindings(b);
    TickOutput o = c.tick(pad(kPadLB), w, view(), 1000);
    CHECK(o.packets.empty());
    CHECK(c.wheelView() && c.wheelView()->index == 0 && c.wheelView()->sector == -1);
    o = c.tick(padR(1, 0, kPadLB), w, view(), 1100);  // pointing right: the third
    CHECK(c.wheelView() && c.wheelView()->sector == 2);
    CHECK_EQ(c.target(), 0u);  // no target picked by the stick
    o = c.tick(padR(1, 0), w, view(), 1200);  // let go
    CHECK(!c.wheelView());
    CHECK_EQ(o.packets.size(), used.packets.size());
    if (!o.packets.empty() && !used.packets.empty()) CHECK(pkt(o, 0) == pkt(used, 0));
    o = c.tick(pad(kPadLB), w, view(), 1300);
    o = c.tick(pad(), w, view(), 1400);  // let go pointing nowhere
    CHECK(o.packets.empty());
    CHECK_EQ(Controller::wheelSlot(1, 7), 25);  // wheel 2: the third row's F8
}

// 3.0.19-beta.34 (the 3D view's concept: «1–9 — умения и предметы панели: по цели под прицелом или по захваченной»):
// a key's attack or slot goes to the 3D view's target (its crosshair's, the one Tab locked) - not the nearest; one no
// longer in the world, or none, as before
TEST(ctl_key_action_goes_to_the_3d_views_target) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 101});  // the nearest
    addMob(w, 110000003, Cell{106, 100});  // under the crosshair
    c.preferTarget(110000003);
    c.keyAction(Action{Action::Kind::Attack});
    PadState p = pad();
    p.keyActs = true;
    TickOutput o = c.tick(p, w, view(), 1000);
    CHECK_EQ(c.target(), 110000003u);
    CHECK(o.packets.size() == 1 && pid(pkt(o, 0)) == 0x0190);
    Controller d(Config{});
    d.preferTarget(110000099);  // gone: the nearest, as before
    d.keyAction(Action{Action::Kind::Attack});
    d.tick(p, w, view(), 1000);
    CHECK_EQ(d.target(), 110000001u);
}

// 3.0.19-beta.35: the pad's own buttons as the keys - its attack (A) on the 3D view's target too
TEST(ctl_pad_attack_goes_to_the_3d_views_target) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 101});  // the nearest
    addMob(w, 110000003, Cell{106, 100});  // under the crosshair
    c.preferTarget(110000003);
    c.tick(pad(), w, view(), 900);
    c.tick(pad(kPadA), w, view(), 1000);
    CHECK_EQ(c.target(), 110000003u);
}

// 3.0.24-beta.115 (the 3D combat concept): in the 3D view (crosshair mode) the keys' attack takes the one hitting the
// character, else the nearest; an auto-picked target is picked again until our first hit when one is 2 steps nearer
namespace {
TickOutput pressAttack(Controller& c, WorldState& w, uint32_t now) {
    c.keyAction(Action{Action::Kind::Attack});
    PadState p = pad();
    p.keyActs = true;
    return c.tick(p, w, view(), now);
}
}  // namespace

TEST(crosshair_mode_attack_takes_the_attacker) {
    Controller c(Config{});
    c.setCrosshairMode(true);
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 100});  // the nearest, idle
    addMob(w, 110000002, Cell{107, 100});  // hitting us
    w.apply(EvAction{110000002, kSelf, 0}, 900);
    pressAttack(c, w, 1000);
    CHECK_EQ(c.target(), 110000002u);
}

TEST(crosshair_mode_repicks_before_first_hit) {
    Controller c(Config{});
    c.setCrosshairMode(true);
    WorldState w = world();
    addMob(w, 110000001, Cell{106, 100});
    pressAttack(c, w, 1000);
    CHECK_EQ(c.target(), 110000001u);
    addMob(w, 110000002, Cell{102, 100});  // 4 steps nearer, came before our first hit
    c.tick(pad(), w, view(), 1100);
    CHECK_EQ(c.target(), 110000002u);
    addMob(w, 110000003, Cell{101, 100});  // 1 step nearer: not worth a switch
    c.tick(pad(), w, view(), 1200);
    CHECK_EQ(c.target(), 110000002u);
}

TEST(crosshair_mode_keeps_target_after_hit) {
    Controller c(Config{});
    c.setCrosshairMode(true);
    WorldState w = world();
    addMob(w, 110000001, Cell{106, 100});
    pressAttack(c, w, 1000);
    w.apply(EvAction{kSelf, 110000001, 0}, 1050);  // our hit lands: the fight is on
    addMob(w, 110000002, Cell{102, 100});
    c.tick(pad(), w, view(), 1100);
    CHECK_EQ(c.target(), 110000001u);
}

TEST(crosshair_mode_never_switches_picked) {
    Controller c(Config{});
    c.setCrosshairMode(true);
    WorldState w = world();
    addMob(w, 110000001, Cell{106, 100});
    c.preferTarget(110000001);  // the 3D view's lock
    pressAttack(c, w, 1000);
    addMob(w, 110000002, Cell{102, 100});
    c.tick(pad(), w, view(), 1100);
    CHECK_EQ(c.target(), 110000001u);
}

TEST(crosshair_mode_off_as_before) {
    Controller c(Config{});
    WorldState w = world();
    addMob(w, 110000001, Cell{102, 100});
    addMob(w, 110000002, Cell{107, 100});
    w.apply(EvAction{110000002, kSelf, 0}, 900);
    pressAttack(c, w, 1000);
    CHECK_EQ(c.target(), 110000001u);  // the nearest, as ever
    addMob(w, 110000003, Cell{101, 100});
    c.tick(pad(), w, view(), 1100);
    CHECK_EQ(c.target(), 110000001u);
}

// 3.0.24-beta.117 (the 3D combat concept: support «прицел на союзнике — умение ему ... иначе — себе»): a support
// skill from a key goes to the 3D view's ally in the catch zone, else to the character itself
TEST(support_key_goes_to_the_aimed_ally) {
    Controller c(Config{});
    WorldState w = partyWorld();
    c.setFriends({kMate, kMate2});
    c.preferFriend(kMate);
    c.keyAction(Action{Action::Kind::Slot, 1});  // F2: Heal from a key
    PadState p = pad();
    p.keyActs = true;
    TickOutput o = c.tick(p, w, view(), 1000);
    CHECK(o.packets.size() == 1 && pid(pkt(o, 0)) == 0x0072 && rd16(pkt(o, 0).data(), 10) == 28 &&
          rd32(pkt(o, 0).data(), 21) == kMate);
}

TEST(support_key_without_ally_goes_to_self) {
    Controller c(Config{});
    WorldState w = partyWorld();
    c.setFriends({kMate, kMate2});
    c.keyAction(Action{Action::Kind::Slot, 1});
    PadState p = pad();
    p.keyActs = true;
    TickOutput o = c.tick(p, w, view(), 1000);
    CHECK(o.packets.size() == 1 && pid(pkt(o, 0)) == 0x0072 && rd32(pkt(o, 0).data(), 21) == kSelf);
}

// 3.0.24-beta.117 (the 3D combat concept: «R — говорить ... сначала то, что под прицелом, иначе ближайшее»): the key's
// talk goes to the 3D view's NPC in its catch zone first, else the nearest as before
TEST(talk_prefers_the_npc_under_the_crosshair) {
    Controller c(Config{});
    WorldState w = npcWorld();
    c.preferNpc(110000102);  // 10 cells west, under the crosshair; the nearest is 3 cells east
    c.keyAction(Action{Action::Kind::Talk});
    PadState p = pad();
    p.keyActs = true;
    TickOutput o = c.tick(p, w, view(), 1000);
    CHECK(!o.packets.empty() && pid(pkt(o, 0)) == 0x0090 && rd32(pkt(o, 0).data(), 2) == 110000102u);
    Controller d(Config{});
    d.preferNpc(0);
    d.keyAction(Action{Action::Kind::Talk});
    o = d.tick(p, w, view(), 1000);
    CHECK(!o.packets.empty() && rd32(pkt(o, 0).data(), 2) == 110000101u);  // none aimed: the nearest
}

// 3.0.27-beta.86: the player's own controller and the MCP's `pad` read as one
TEST(pad_the_mcps_buttons_beside_the_players_own) {
    PadState own, other;
    own.buttons = kPadX;
    CHECK(!together(own, other).connected && together(own, other).buttons == kPadX);  // the MCP's not there
    other.connected = true;
    other.buttons = kPadDown | kPadLT;
    const PadState alone = together(PadState{}, other);
    CHECK(alone.connected && alone.buttons == kPadDown && alone.lt == 1 && alone.rt == 0);  // a trigger is no button
    own.connected = true, own.lx = 0.5f, own.rt = 0.75f;
    const PadState both = together(own, other);
    CHECK(both.connected && both.buttons == (kPadX | kPadDown));
    CHECK(both.lx == 0.5f && both.lt == 1 && both.rt == 0.75f);
}
