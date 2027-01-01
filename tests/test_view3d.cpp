// 3.0.19-beta.6 (the owner: «давай попробуем ... чтобы сразу получить качественную картинку»): the 3D view - the game's
// own camera replaced from the character's eyes or from behind
// (concept https://claude.ai/artifact/RadnVxG35hjE9d8HgdqzAy)
#include <cmath>
#include <cstdint>
#include <limits>

#include <string>
#include <vector>

#include "core/config.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "core/view3d.hpp"
#include "shader_text.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {
bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }
}  // namespace

TEST(view3d_modes_cycle_normal_behind_first) {
    CHECK(view3d::next(view3d::Mode::Off) == view3d::Mode::Behind);
    CHECK(view3d::next(view3d::Mode::Behind) == view3d::Mode::First);
    CHECK(view3d::next(view3d::Mode::First) == view3d::Mode::Off);
    CHECK(view3d::fovFor(view3d::Mode::Off) == 15.0f);  // the game's own
    CHECK(view3d::fovFor(view3d::Mode::First) > 60.0f);
    CHECK(view3d::fovFor(view3d::Mode::Behind) > 45.0f);
}

// 3.0.21-beta.12 (the owner: «пора кнопку в интерфейс с 3д режимами вставить»): a view's own button - pressed, that
// view; pressed while it is the view, the game's own back (each button one thing: its view on and off)
TEST(view3d_a_views_button_turns_it_on_and_off) {
    using view3d::Mode;
    CHECK(view3d::pressed(Mode::Off, Mode::Behind) == Mode::Behind);
    CHECK(view3d::pressed(Mode::Off, Mode::First) == Mode::First);
    CHECK(view3d::pressed(Mode::Behind, Mode::First) == Mode::First);  // straight to the other, no round by the key
    CHECK(view3d::pressed(Mode::First, Mode::Behind) == Mode::Behind);
    CHECK(view3d::pressed(Mode::Behind, Mode::Behind) == Mode::Off);
    CHECK(view3d::pressed(Mode::First, Mode::First) == Mode::Off);
    CHECK(view3d::pressed(Mode::First, Mode::Off) == Mode::Off);
}

TEST(view3d_mouse_turns_by_the_sign_and_holds_the_pitch) {
    view3d::Look l;
    view3d::turn(l, 100.0f, 0.0f, 0.15f, 1.0f);
    CHECK(near(l.yaw, 15.0f));
    view3d::turn(l, 100.0f, 0.0f, 0.15f, -1.0f);  // the game's yaw the other way round
    CHECK(near(l.yaw, 0.0f));
    view3d::turn(l, -100.0f, 0.0f, 0.15f, 1.0f);
    CHECK(near(l.yaw, 345.0f));  // kept in 0-360 as the game keeps its own
    view3d::turn(l, 0.0f, -100.0f, 0.15f, 1.0f);  // the mouse up (y less): looking up
    CHECK(near(l.pitch, 15.0f));
    view3d::turn(l, 0.0f, -10000.0f, 0.15f, 1.0f);
    CHECK(near(l.pitch, view3d::kPitchMost));
    view3d::turn(l, 0.0f, 10000.0f, 0.15f, 1.0f);
    CHECK(near(l.pitch, -view3d::kPitchMost));
}

TEST(view3d_first_person_eye_over_the_feet_looking_along_the_pitch) {
    const float feet[3] = {100.0f, -5.0f, 200.0f};  // y down: up is -y
    const float ahead[3] = {0.0f, 0.0f, 1.0f};
    const float up[3] = {0.0f, -1.0f, 0.0f};
    float eye[3], target[3];
    view3d::place(view3d::Mode::First, feet, ahead, up, 0.0f, eye, target);
    CHECK(near(eye[0], 100.0f) && near(eye[1], -5.0f - view3d::kEyeHeight) && near(eye[2], 200.0f));
    CHECK(near(target[0] - eye[0], 0.0f) && near(target[1] - eye[1], 0.0f) && target[2] > eye[2]);
    view3d::place(view3d::Mode::First, feet, ahead, up, 30.0f, eye, target);  // looking up: target higher (less y)
    CHECK(target[1] < eye[1]);
}

TEST(view3d_behind_the_eye_back_and_above_the_head) {
    const float feet[3] = {0.0f, 0.0f, 0.0f};
    const float ahead[3] = {1.0f, 0.0f, 0.0f};
    const float up[3] = {0.0f, -1.0f, 0.0f};
    float eye[3], target[3];
    view3d::place(view3d::Mode::Behind, feet, ahead, up, -15.0f, eye, target);
    CHECK(eye[0] < -20.0f);   // behind: against the way it looks
    CHECK(eye[1] < -10.0f);   // above the head (y down)
    CHECK(target[0] > eye[0]);
}

TEST(view3d_look_at_as_the_game_builds_it) {
    // the game's LookAt 0x409540: right = up x forward, then forward x right; the last row the move
    const float eye[3] = {10.0f, -20.0f, 30.0f};
    const float at[3] = {10.0f, -20.0f, 40.0f};
    const float up[3] = {0.0f, -1.0f, 0.0f};
    float m[12];
    view3d::lookAt(eye, at, up, m);
    // a point ahead lands at view z = its distance, x = y = 0
    const float p[3] = {10.0f, -20.0f, 55.0f};
    const float x = p[0] * m[0] + p[1] * m[3] + p[2] * m[6] + m[9];
    const float y = p[0] * m[1] + p[1] * m[4] + p[2] * m[7] + m[10];
    const float z = p[0] * m[2] + p[1] * m[5] + p[2] * m[8] + m[11];
    CHECK(near(x, 0.0f) && near(y, 0.0f) && near(z, 25.0f));
    float inv[12];
    view3d::inverse(m, inv);
    // the inverse takes view space back to the world: the eye at the origin
    CHECK(near(inv[9], 10.0f) && near(inv[10], -20.0f) && near(inv[11], 30.0f));
}

TEST(view3d_forward_and_turn_sign_from_the_games_own_matrix) {
    // the game's matrix for yaw 0: forward +z, its right column whatever its up made it
    const float eye[3] = {0.0f, -50.0f, -50.0f};
    const float at[3] = {0.0f, 0.0f, 0.0f};
    const float up[3] = {0.0f, -1.0f, 0.0f};
    float m[12];
    view3d::lookAt(eye, at, up, m);
    float ahead[3];
    CHECK(view3d::ahead(m, ahead));
    CHECK(near(ahead[0], 0.0f) && near(ahead[1], 0.0f) && near(ahead[2], 1.0f));
    // the yaw grows toward (sin, 0, cos): +x at yaw 0 - the screen's right or left by the right column
    const float sign = view3d::turnSign(m, 0.0f);
    const float right[3] = {m[0], m[3], m[6]};
    CHECK(sign == (right[0] > 0.0f ? 1.0f : -1.0f));
}

TEST(view3d_sky_by_the_night_and_under_a_vault) {
    const view3d::Sky day = view3d::skyOf(0.0f, false), night = view3d::skyOf(1.0f, false);
    const view3d::Sky vault = view3d::skyOf(0.0f, true);
    CHECK(day.horizon[2] > night.horizon[2] && day.horizon[0] > 0.5f);  // light by day, dark at night
    CHECK(vault.horizon[0] < 0.1f && vault.reach < day.reach);         // a dungeon: dark, the haze nearer
    CHECK(day.reach > 1000.0f);
}

// 3.0.19-beta.7: the game's wheel zoom moves the camera behind nearer or further back
// 3.0.19-beta.15 (R-YCGGJR: the game zoomed out to 521 put the camera 78 behind, into the houses): the 3D view starts
// kBehindDistance behind whatever the game's zoom; the wheel moves it from there by its share
// 3.0.29-beta.68: the game's zoom held, each change of it a notch of the wheel's
TEST(view3d_the_wheel_sets_the_distance_behind) {
    constexpr float kNotch = 24.3f;  // the game's (uaRO.exe 0x69F3E8)
    const float held = view3d::heldZoom(false, 0, 0);
    CHECK(held - kNotch > 230.0f && held + kNotch < 300.0f);     // a building's own limits
    CHECK_EQ(view3d::heldZoom(true, 200, 70), 235.0f);           // moscovia's field: 200 to 270
    CHECK_EQ(view3d::heldZoom(true, 400, 0), 400.0f);            // jupe_gate: one distance alone
    CHECK_EQ(view3d::heldZoom(true, 0, 0), held);
    const float out = view3d::behindMoved(view3d::kBehindDistance, held + kNotch, held);
    CHECK(out > view3d::kBehindDistance + 3.0f && out < view3d::kBehindDistance + 5.0f);
    CHECK(std::fabs(view3d::behindMoved(out, held - kNotch, held) - view3d::kBehindDistance) < 1e-3f);
    CHECK_EQ(view3d::behindMoved(30.0f, held, held), 30.0f);
    float d = view3d::kBehindIndoors;
    int notches = 0;
    for (; d < view3d::kBehindFarthest && notches < 50; ++notches) d = view3d::behindMoved(d, held + kNotch, held);
    CHECK(d == view3d::kBehindFarthest && notches > 12 && notches < 24);  // all the way, in a house too
    for (notches = 0; d > view3d::kBehindNearest && notches < 50; ++notches)
        d = view3d::behindMoved(d, held - kNotch, held);
    CHECK(d == view3d::kBehindNearest && notches < 24);
    CHECK(view3d::behindMoved(45.0f, -1.0f, held) == 45.0f && view3d::behindMoved(45.0f, 300.0f, 0.0f) == 45.0f);
    CHECK(view3d::behindMoved(45.0f, std::nanf(""), held) == 45.0f);
    const float feet[3] = {0.0f, 0.0f, 0.0f}, ahead[3] = {1.0f, 0.0f, 0.0f}, up[3] = {0.0f, -1.0f, 0.0f};
    float nearEye[3], farEye[3], target[3];
    view3d::place(view3d::Mode::Behind, feet, ahead, up, 0.0f, nearEye, target, 25.0f);
    view3d::place(view3d::Mode::Behind, feet, ahead, up, 0.0f, farEye, target, 120.0f);
    CHECK(farEye[0] < nearEye[0] - 90.0f);
}

// 3.0.19-beta.10: [view3d] - the field of view from the eyes and from behind, the mouse's speed; in «Гра» under its
// own heading «3D-режим», applied at once
TEST(config_view3d_defaults_and_limits) {
    const Config d = parseConfig("");
    CHECK(d.view3dFovFirst == 70 && d.view3dFovBehind == 60 && d.view3dMouse == 100);
    const Config c = parseConfig("[view3d]\nfov_first = 85\nfov_behind = 50\nmouse = 150\n");
    CHECK(c.view3dFovFirst == 85 && c.view3dFovBehind == 50 && c.view3dMouse == 150);
    const Config low = parseConfig("[view3d]\nfov_first = 10\nfov_behind = 10\nmouse = 1\n");
    CHECK(low.view3dFovFirst == 50 && low.view3dFovBehind == 40 && low.view3dMouse == 25);
    const Config high = parseConfig("[view3d]\nfov_first = 200\nfov_behind = 200\nmouse = 999\n");
    CHECK(high.view3dFovFirst == 100 && high.view3dFovBehind == 90 && high.view3dMouse == 300);
    CHECK(parseConfig("[view3d]\nfov_first = wide\n").view3dFovFirst == 70);
}

TEST(view3d_fov_from_the_settings) {
    CHECK(view3d::fovFor(view3d::Mode::First, 85, 50) == 85.0f);
    CHECK(view3d::fovFor(view3d::Mode::Behind, 85, 50) == 50.0f);
    CHECK(view3d::fovFor(view3d::Mode::Off, 85, 50) == 15.0f);
    CHECK(view3d::fovFor(view3d::Mode::First, 70, 60) == view3d::fovFor(view3d::Mode::First));
    CHECK(view3d::fovFor(view3d::Mode::Behind, 70, 60) == view3d::fovFor(view3d::Mode::Behind));
}

TEST(schema_view3d_rows_on_the_game_page) {
    const Config d = parseConfig("");
    const char* keys[] = {"view3d.fov_first", "view3d.fov_behind", "view3d.mouse"};
    const char* tokens[] = {"70", "60", "100"};
    for (int i = 0; i < 3; ++i) {
        const settings::IniSetting* s = settings::findSetting(keys[i]);
        CHECK(s != nullptr);
        if (!s) continue;
        CHECK(s->page == settings::Page::Game && s->control == settings::Control::Slider);
        CHECK(settings::tokenOf(*s, d) == tokens[i]);
        CHECK(appliesNow(keys[i]));
    }
}

TEST(live_config_takes_the_view3d_rows_at_once) {
    const Config running = parseConfig("");
    const Config file = parseConfig("[view3d]\nfov_first = 90\nfov_behind = 45\nmouse = 200\n");
    const LiveUpdate u = liveUpdate(running, file);
    CHECK(u.next.view3dFovFirst == 90 && u.next.view3dFovBehind == 45 && u.next.view3dMouse == 200);
    CHECK(u.applied.size() == 3);
}

// 3.0.19-beta.10: behind - the ground between the head and the eye (a wall, a cliff, the ground itself when looking
// up) brings the eye in front of it: the free distance back from the head along the view
TEST(view3d_behind_free_ground_keeps_the_distance) {
    const float feet[3] = {0.0f, 0.0f, 0.0f}, ahead[3] = {1.0f, 0.0f, 0.0f}, up[3] = {0.0f, -1.0f, 0.0f};
    float eye[3], target[3];
    view3d::place(view3d::Mode::Behind, feet, ahead, up, -15.0f, eye, target, 45.0f);
    CHECK(view3d::freeDistance(eye, target, 45.0f, [](float, float) { return 0.0f; }) == 45.0f);
}

TEST(view3d_behind_a_wall_brings_the_eye_in_front_of_it) {
    const float feet[3] = {0.0f, 0.0f, 0.0f}, ahead[3] = {1.0f, 0.0f, 0.0f}, up[3] = {0.0f, -1.0f, 0.0f};
    const auto wall = [](float x, float) { return x < -20.0f ? -100.0f : 0.0f; };  // 100 high behind x = -20
    float eye[3], target[3];
    view3d::place(view3d::Mode::Behind, feet, ahead, up, 0.0f, eye, target, 45.0f);
    const float free = view3d::freeDistance(eye, target, 45.0f, wall);
    CHECK(free >= 18.0f && free <= 20.0f);
    view3d::place(view3d::Mode::Behind, feet, ahead, up, 0.0f, eye, target, free);
    CHECK(eye[0] >= -20.0f && eye[0] < -10.0f);
}

TEST(view3d_behind_looking_up_comes_in_over_the_ground) {
    const float feet[3] = {0.0f, 0.0f, 0.0f}, ahead[3] = {1.0f, 0.0f, 0.0f}, up[3] = {0.0f, -1.0f, 0.0f};
    float eye[3], target[3];
    view3d::place(view3d::Mode::Behind, feet, ahead, up, 40.0f, eye, target, 45.0f);
    CHECK(eye[1] > 0.0f);  // under the ground at the whole distance
    const float free = view3d::freeDistance(eye, target, 45.0f, [](float, float) { return 0.0f; });
    CHECK(free < 45.0f && free > view3d::kPullNearest);
    view3d::place(view3d::Mode::Behind, feet, ahead, up, 40.0f, eye, target, free);
    CHECK(eye[1] < -view3d::kPullMargin);  // over it
}

TEST(view3d_behind_against_a_wall_keeps_the_nearest) {
    const float feet[3] = {0.0f, 0.0f, 0.0f}, ahead[3] = {1.0f, 0.0f, 0.0f}, up[3] = {0.0f, -1.0f, 0.0f};
    float eye[3], target[3];
    view3d::place(view3d::Mode::Behind, feet, ahead, up, 0.0f, eye, target, 45.0f);
    const auto wall = [](float x, float) { return x < -1.0f ? -100.0f : 0.0f; };  // right behind the head
    const float free = view3d::freeDistance(eye, target, 45.0f, wall);
    CHECK(free == view3d::kPullNearest);
}

// 3.0.19-beta.11 (the concept's decision: «Tab lock YES but the mouse stays free - only a light pull of the crosshair
// near the target»): the point the game's cursor is put at - on a monster under the crosshair, pulled into one near it
TEST(view3d_aim_on_a_monster_stays) {
    const std::vector<view3d::AimBox> boxes = {{7, 90, 80, 110, 120}};
    const view3d::Aim a = view3d::aimAt(boxes, 100, 100, 30, 0, 100);
    CHECK(a.id == 7 && a.x == 100 && a.y == 100);
}

TEST(view3d_aim_near_a_monster_pulled_into_it) {
    const std::vector<view3d::AimBox> boxes = {{7, 120, 80, 140, 120}};
    const view3d::Aim a = view3d::aimAt(boxes, 100, 100, 30, 0, 100);
    CHECK(a.id == 7);
    CHECK(a.x > 120 && a.x < 140 && a.y == 100);
}

TEST(view3d_aim_far_from_any_stays_at_the_crosshair) {
    const std::vector<view3d::AimBox> boxes = {{7, 200, 80, 220, 120}};
    const view3d::Aim a = view3d::aimAt(boxes, 100, 100, 30, 0, 100);
    CHECK(a.id == 0 && a.x == 100 && a.y == 100);
}

TEST(view3d_aim_the_nearer_of_two_and_the_one_under_it_first) {
    const std::vector<view3d::AimBox> two = {{7, 125, 80, 140, 120}, {8, 60, 80, 90, 120}};
    CHECK(view3d::aimAt(two, 100, 100, 30, 0, 100).id == 8);  // 10 off against 25
    const std::vector<view3d::AimBox> under = {{7, 95, 80, 140, 120}, {8, 60, 80, 99, 120}};
    CHECK(view3d::aimAt(under, 97, 100, 30, 8, 100).id == 8);  // both under it: the locked one
    const std::vector<view3d::AimBox> other = {{7, 90, 80, 110, 120}, {8, 150, 80, 170, 120}};
    CHECK(view3d::aimAt(other, 100, 100, 30, 8, 100).id == 7);  // the one under the crosshair before the locked one
}

TEST(view3d_aim_the_locked_one_pulls_from_farther) {
    const std::vector<view3d::AimBox> boxes = {{7, 160, 80, 180, 120}};  // 60 off
    CHECK(view3d::aimAt(boxes, 100, 100, 30, 0, 100).id == 0);
    const view3d::Aim a = view3d::aimAt(boxes, 100, 100, 30, 7, 100);
    CHECK(a.id == 7 && a.x > 160 && a.x < 180);
}

TEST(view3d_tab_locks_the_nearest_then_the_next) {
    const std::vector<view3d::AimBox> boxes = {{1, 190, 90, 200, 110}, {2, 105, 90, 115, 110}, {3, 140, 90, 150, 110}};
    CHECK(view3d::nextLock(boxes, 100, 100, 0) == 2);
    CHECK(view3d::nextLock(boxes, 100, 100, 2) == 3);
    CHECK(view3d::nextLock(boxes, 100, 100, 3) == 1);
    CHECK(view3d::nextLock(boxes, 100, 100, 1) == 2);   // round again
    CHECK(view3d::nextLock(boxes, 100, 100, 99) == 2);  // the locked one gone: the nearest
    CHECK(view3d::nextLock({}, 100, 100, 2) == 0);      // none on the screen: unlocked
}

TEST(view3d_monster_classes) {
    CHECK(!view3d::monsterClass(0) && !view3d::monsterClass(45) && !view3d::monsterClass(1000));
    CHECK(view3d::monsterClass(1001) && view3d::monsterClass(1002) && view3d::monsterClass(3999));
    CHECK(!view3d::monsterClass(4000));
}

// 3.0.19-beta.12 (R-ZQWGVD: behind, the eye went into Morocc's buildings - a roof edge-on, a striped slab): the game's
// boxes of things (a model's OBB, a ground node's) - where the way back from the head goes into one
TEST(view3d_box_entered_on_the_way) {
    view3d::Box b;  // 10 x 10 x 10 round (-30, 0, 0), the world's axes
    b.centre[0] = -30.0f;
    b.half[0] = b.half[1] = b.half[2] = 5.0f;
    const float head[3] = {0.0f, 0.0f, 0.0f}, eye[3] = {-50.0f, 0.0f, 0.0f};
    CHECK(near(view3d::entersAt(b, head, eye), 0.5f));  // at x = -25 of the 50
    const float aside[3] = {-50.0f, 0.0f, 20.0f};
    CHECK(view3d::entersAt(b, head, aside) < 0.0f);  // past its side
    const float shortEye[3] = {-20.0f, 0.0f, 0.0f};
    CHECK(view3d::entersAt(b, head, shortEye) < 0.0f);  // ends before it
    const float inside[3] = {-30.0f, 0.0f, 0.0f};
    CHECK(view3d::entersAt(b, inside, eye) < 0.0f);  // the head in it: not this one's
    CHECK(view3d::crosses(b, inside, eye) && view3d::crosses(b, head, eye) && !view3d::crosses(b, head, shortEye));
}

TEST(view3d_box_turned_and_scaled_axes) {
    view3d::Box b;  // turned 45 degrees round y, its axes twice as long (the half sizes in their units)
    const float k = 2.0f * 0.70710678f;
    b.centre[0] = -30.0f;
    b.axis[0][0] = k, b.axis[0][2] = k;
    b.axis[1][1] = 2.0f;
    b.axis[2][0] = -k, b.axis[2][2] = k;
    b.half[0] = b.half[1] = b.half[2] = 2.5f;  // 5 world units
    const float head[3] = {0.0f, 0.0f, 0.0f}, eye[3] = {-50.0f, 0.0f, 0.0f};
    const float t = view3d::entersAt(b, head, eye);
    CHECK(t > 0.0f && near(t * 50.0f, 30.0f - 5.0f * 1.41421356f, 0.05f));  // its corner towards the head
}

TEST(view3d_behind_brought_in_before_a_building) {
    const float feet[3] = {0.0f, 0.0f, 0.0f}, ahead[3] = {1.0f, 0.0f, 0.0f}, up[3] = {0.0f, -1.0f, 0.0f};
    float eye[3], target[3];
    view3d::place(view3d::Mode::Behind, feet, ahead, up, 0.0f, eye, target, 60.0f);
    view3d::Box house;  // 40 wide, 30 high, from x = -30 back
    house.centre[0] = -50.0f, house.centre[1] = -15.0f, house.centre[2] = 0.0f;
    house.half[0] = 20.0f, house.half[1] = 15.0f, house.half[2] = 30.0f;
    const float free = view3d::freeOfBoxes(eye, target, 60.0f, {house});
    CHECK(free < 30.0f && free >= view3d::kPullNearest);
    CHECK(view3d::freeOfBoxes(eye, target, 60.0f, {}) == 60.0f);
    view3d::Box around = house;  // the head in it (a hall): no pull
    around.centre[0] = 0.0f, around.half[0] = 100.0f;
    CHECK(view3d::freeOfBoxes(eye, target, 60.0f, {around}) == 60.0f);
}

// 3.0.19-beta.18 (R-57KBSF «некоторые нпс утоплены в пол»): the game keeps a sprite a few units nearer than its feet
// by its rhw (~4.7 at its own distance 300); seen from the eyes that is a hundredth of a unit, the ground in front of
// the feet over them. In the 3D view a character's, a monster's, an NPC's sprite comes kSpriteNearer of its distance
// nearer (kSpriteNearerMost at most), never past the near plane; behind it (z below 0) or behind the eye kept as it is
namespace {
float gameZ(float viewZ) { return 1500.0f / 1490.0f * (1.0f - 10.0f / viewZ); }
}  // namespace

TEST(view3d_sprites_nearer_by_their_distance) {
    CHECK(near(view3d::spriteDepth(gameZ(100.0f), 0.01f), gameZ(96.0f), 1e-6f));    // 4 of 100
    CHECK(near(view3d::spriteDepth(gameZ(50.0f), 0.02f), gameZ(48.0f), 1e-6f));     // 2 of 50
    CHECK(near(view3d::spriteDepth(gameZ(400.0f), 0.0025f), gameZ(392.0f), 1e-6f));  // 8 at most
    CHECK(view3d::spriteDepth(gameZ(10.2f), 1.0f / 10.2f) == 0.0f);  // to the near plane, not past it
    const float tooNear = gameZ(5.0f);                               // nearer than the near plane: cut as before
    CHECK(view3d::spriteDepth(tooNear, 0.2f) == tooNear);
    CHECK(view3d::spriteDepth(0.5f, -0.1f) == 0.5f && view3d::spriteDepth(0.5f, 0.0f) == 0.5f);  // behind the eye
    float last = -1.0f;  // the farther stays the farther
    for (float d = 11.0f; d < 1500.0f; d *= 1.3f) {
        const float z = view3d::spriteDepth(gameZ(d), 1.0f / d);
        CHECK(z > last && z < gameZ(d));
        last = z;
    }
}

// 3.0.19-beta.18 (R-57KBSF «вижу свою или голову пеко ... когда иду и она мигает»): behind, the character's own
// picture left out under kOwnNear and shown again only past kOwnShownAgain - the eye pulled in and let out by a step
// at the walls no longer turns it on and off; from the eyes always out, the game's own view never
TEST(view3d_own_picture_out_near_with_a_margin) {
    using view3d::Mode;
    CHECK(view3d::ownOut(Mode::First, 0.0f, false) && view3d::ownOut(Mode::First, 80.0f, false));
    CHECK(!view3d::ownOut(Mode::Off, 5.0f, true));
    CHECK(!view3d::ownOut(Mode::Behind, 30.0f, false) && !view3d::ownOut(Mode::Behind, 30.0f, true));
    CHECK(view3d::ownOut(Mode::Behind, 11.0f, false));
    CHECK(view3d::ownOut(Mode::Behind, 14.0f, true) && !view3d::ownOut(Mode::Behind, 14.0f, false));
    CHECK(!view3d::ownOut(Mode::Behind, view3d::kOwnShownAgain + 0.5f, true));
    CHECK(!view3d::ownOut(Mode::Behind, 0.0f, false) && !view3d::ownOut(Mode::Behind, 0.0f, true));  // not yet known
    CHECK(view3d::kOwnNear < view3d::kOwnShownAgain);
}

// 3.0.19-beta.24 (R-T9FPZZ «лучше но еще не то», 49.7 fps: the renderer's drawing 14.4 ms a frame, 8.9 of it the
// game's own draws - from the eyes it draws all to 1500 ahead -, the game's thread 11.3): [view3d] distance - how far
// the game culls its world in the 3D view (its frustum's far 0x69C5DC), the haze whole there, the own ground just past
TEST(config_view3d_distance_defaults_and_limits) {
    CHECK(parseConfig("").view3dDistance == view3d::kSightDefault);
    CHECK(parseConfig("[view3d]\ndistance = 1000\n").view3dDistance == 1000);
    CHECK(parseConfig("[view3d]\ndistance = 100\n").view3dDistance == view3d::kSightLeast);
    CHECK(parseConfig("[view3d]\ndistance = 9000\n").view3dDistance == view3d::kSightMost);
    CHECK(parseConfig("[view3d]\ndistance = far\n").view3dDistance == view3d::kSightDefault);
    CHECK(view3d::kSightLeast == 800 && view3d::kSightMost == 1500 && view3d::kSightDefault == 1200);
    const settings::IniSetting* row = settings::findSetting("view3d.distance");
    CHECK(row != nullptr);
    if (row) {
        CHECK(row->page == settings::Page::Game && row->control == settings::Control::Slider);
        CHECK(settings::tokenOf(*row, parseConfig("")) == "1200");
    }
    CHECK(appliesNow("view3d.distance"));
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[view3d]\ndistance = 900\n"));
    CHECK(u.next.view3dDistance == 900 && u.applied.size() == 1);
}

TEST(view3d_haze_whole_at_the_sight) {
    const float outdoors = view3d::skyOf(0.0f, false).reach, vault = view3d::skyOf(0.0f, true).reach;
    CHECK(view3d::hazeReach(outdoors, 1500.0f) == 1500.0f - view3d::kHazeWholePast);
    CHECK(view3d::hazeReach(outdoors, 1000.0f) == 1000.0f - view3d::kHazeWholePast);
    CHECK(view3d::hazeReach(vault, 1200.0f) == vault);  // a dungeon's nearer already
    CHECK(view3d::hazeReach(outdoors, 0.0f) > 0.0f);     // nonsense: never none
}

// 3.0.27-beta.52 (TestHD 22.12, from over alb2trea, Turtle Island and Nameless Island: a line across the far sea, 40
// of 255 darker over it): the sky's rays add their whole light to what is drawn and 0.3 of it where nothing is - the
// sea past the last of its bed among it, and the land's end against the sky's painted land. In the 3D view what is
// far takes ever less of them, by its horizon as little as the sky: one share on both sides, no line
TEST(view3d_the_suns_rays_fade_to_the_skys_share_by_the_horizon) {
    const float horizon = 2835.0f;  // alb2trea's
    const view3d::RaysFade f = view3d::raysFade(horizon);
    CHECK(f.from > 1200.0f);  // the map about the character as it was
    CHECK(f.to < 0.9f * horizon);
    hlsl::Shader s;
    s.holeX = f.from, s.holeY = f.to;
    CHECK(s.raysShare(0.0f) == 1.0f && s.raysShare(f.from) == 1.0f);
    CHECK(std::fabs(s.raysShare(f.to) - 0.3f) < 1e-6f && std::fabs(s.raysShare(1.0e4f) - 0.3f) < 1e-6f);  // the sky's
    float before = 1.0f;
    for (float d = f.from; d <= f.to; d += 20.0f) {
        const float now = s.raysShare(d);
        CHECK(now <= before && before - now < 0.02f);  // no step on the way
        before = now;
    }
    // the game's own view (no horizon in it): the whole at any distance
    const view3d::RaysFade none = view3d::raysFade(0.0f);
    s.holeX = none.from, s.holeY = none.to;
    CHECK(s.raysShare(1500.0f) == 1.0f && none.to == 0.0f);
}

// 3.0.19-beta.31 (the testers: in the 3D view «на себе неможливо накласти бафи, аля хіл ітд, і неможливо скастувати на
// моба скіл який вимагає кліка по мобу»): whom a skill the game waits a target for goes to at a left press
TEST(view3d_skill_target_at_a_press) {
    constexpr uint32_t own = 2000001, monster = 110000123, player = 2000777, homun = 110000999, npc = 110000555;
    using view3d::skillTargetOf;
    // an enemy's skill: the monster under the crosshair, else the one it is pulled onto, else none (the game's)
    CHECK_EQ(skillTargetOf(2, monster, 1002, 0, own, false), monster);
    CHECK_EQ(skillTargetOf(2, 0, -1, monster, own, false), monster);
    CHECK_EQ(skillTargetOf(2, 0, -1, 0, own, false), 0u);
    CHECK_EQ(skillTargetOf(2, npc, 101, monster, own, false), monster);  // an NPC under it: the pulled one
    CHECK_EQ(skillTargetOf(2, npc, 45, 0, own, false), 0u);              // a warp
    CHECK_EQ(skillTargetOf(2, player, 4010, 0, own, false), player);     // another player (the castles' wars)
    // a friend's: a player, a homunculus under it; a monster with Shift (as the game wants); else the character
    CHECK_EQ(skillTargetOf(4, player, 4010, 0, own, false), player);
    CHECK_EQ(skillTargetOf(4, player, 7, 0, own, false), player);
    CHECK_EQ(skillTargetOf(4, homun, 6001, 0, own, false), homun);
    CHECK_EQ(skillTargetOf(4, monster, 1002, monster, own, false), own);  // a Heal while fighting: on itself
    CHECK_EQ(skillTargetOf(4, monster, 1002, monster, own, true), monster);
    CHECK_EQ(skillTargetOf(4, 0, -1, 0, own, false), own);
    CHECK_EQ(skillTargetOf(4, npc, 101, 0, own, false), own);
    CHECK_EQ(skillTargetOf(4, own, 4010, 0, own, false), own);
    // no wait, a place's (1), a trap's (5): the game's
    CHECK_EQ(skillTargetOf(0, monster, 1002, monster, own, false), 0u);
    CHECK_EQ(skillTargetOf(1, monster, 1002, monster, own, false), 0u);
    CHECK_EQ(skillTargetOf(5, monster, 1002, monster, own, false), 0u);
}

// The homunculus' and the mercenary's own skills go through those (uaRO.exe FUN_00562580): left to the game
TEST(view3d_companion_skills_left_to_the_game) {
    using view3d::companionSkill;
    CHECK(companionSkill(8000) && companionSkill(8013) && companionSkill(8016));  // a homunculus'
    CHECK(companionSkill(8200) && companionSkill(8237));                          // a mercenary's
    CHECK(!companionSkill(7999) && !companionSkill(8017) && !companionSkill(8199) && !companionSkill(8238));
    CHECK(!companionSkill(28) && !companionSkill(271));  // Heal, Asura
}

// 3.0.19-beta.32: [view3d] vault - a dungeon's vault in the 3D view (core/cave_vault), on unless the file says 0; in
// «Гра» under «3D-режим»; an effect's field the renderers get (EffectSettings), at once
TEST(config_view3d_vault_on_by_default_and_live) {
    CHECK(parseConfig("").effects.caveVault);
    CHECK(!parseConfig("[view3d]\nvault = 0\n").effects.caveVault);
    CHECK(parseConfig("[view3d]\nvault = 1\n").effects.caveVault);
    const settings::IniSetting* row = settings::findSetting("view3d.vault");
    CHECK(row != nullptr);
    if (row) {
        CHECK(row->page == settings::Page::Game && row->control == settings::Control::Check);
        CHECK(settings::tokenOf(*row, parseConfig("")) == "1");
    }
    CHECK(appliesNow("view3d.vault"));
    const LiveUpdate u = liveUpdate(parseConfig(""), parseConfig("[view3d]\nvault = 0\n"));
    CHECK(!u.next.effects.caveVault);
    CHECK(!(parseConfig("").effects == parseConfig("[view3d]\nvault = 0\n").effects));  // the renderer told
}

// 3.0.19-beta.34 (the 3D view's concept: «Колесо: ... от первого лица: смена цели среди тех, что в прицеле»): the
// wheel from the eyes steps the lock either way - the one before as the next one's way back, round
TEST(view3d_lock_steps_back_too) {
    const std::vector<view3d::AimBox> boxes = {{1, 300, 80, 340, 120}, {2, 90, 90, 110, 110}, {3, 140, 90, 160, 110}};
    CHECK(view3d::nextLock(boxes, 100, 100, 2, -1) == 1);  // 2 the nearest, 3 next, 1 last: before 2 comes 1
    CHECK(view3d::nextLock(boxes, 100, 100, 1, -1) == 3);
    CHECK(view3d::nextLock(boxes, 100, 100, 0, -1) == 2);  // none locked: the nearest either way
    CHECK(view3d::nextLock(boxes, 100, 100, 2, 1) == 3);   // as before
}

// 3.0.19-beta.36 (the owner: «автонаводка на мобов раздражает, можно без нее?»): [view3d] aim_pull - the crosshair
// pulled onto a monster near it and the locked one, off unless the file says 1; off: the monster right under it alone
TEST(config_view3d_aim_pull_off_by_default) {
    CHECK(!parseConfig("").view3dAimPull);
    CHECK(parseConfig("[view3d]\naim_pull = 1\n").view3dAimPull);
    const settings::IniSetting* row = settings::findSetting("view3d.aim_pull");
    CHECK(row != nullptr);
    if (row) CHECK(row->page == settings::Page::Game && settings::tokenOf(*row, parseConfig("")) == "0");
    CHECK(appliesNow("view3d.aim_pull"));
    CHECK(liveUpdate(parseConfig(""), parseConfig("[view3d]\naim_pull = 1\n")).next.view3dAimPull);
    // no pull: the one under the crosshair as it is, none near it, not the locked one from afar
    const std::vector<view3d::AimBox> boxes = {{5, 90, 90, 110, 110}, {6, 130, 90, 150, 110}};
    const view3d::Aim under = view3d::aimAt(boxes, 100, 100, 0, 6, 0);
    CHECK(under.id == 5 && under.x == 100 && under.y == 100);
    const view3d::Aim none = view3d::aimAt(boxes, 120, 100, 0, 6, 0);
    CHECK(none.id == 0 && none.x == 120 && none.y == 100);
}

// 3.0.19-beta.36 (the concept's threat's arc): [view3d] threat - on unless the file says 0
TEST(config_view3d_threat_on_by_default) {
    CHECK(parseConfig("").view3dThreat);
    CHECK(!parseConfig("[view3d]\nthreat = 0\n").view3dThreat);
    CHECK(settings::findSetting("view3d.threat") != nullptr);
    CHECK(!liveUpdate(parseConfig(""), parseConfig("[view3d]\nthreat = 0\n")).next.view3dThreat);
}

// 3.0.27-beta.46 (TestHD 22.12, Hugel after Rachel with the free camera on: its eye stayed at the last map's place, far
// off the new one's - nothing of the map in sight): on another map, or left past its reach by a character gone off (a
// wing), it starts again from the character; on the same map within its reach it stays where it was left
TEST(view3d_the_free_camera_by_the_character_again_on_another_map) {
    const float feet[3] = {450, 0, 1150};
    const float left[3] = {300, -300, 900};
    CHECK(!view3d::freeEyeLost(false, left, feet));
    CHECK(view3d::freeEyeLost(true, left, feet));
    const float held[3] = {450, 0, 1150 + view3d::kFreeReach};  // held at its reach by the keys (keepWithin)
    CHECK(!view3d::freeEyeLost(false, held, feet));
    const float off[3] = {450, 0, 1150 + view3d::kFreeReach * 1.2f};
    CHECK(view3d::freeEyeLost(false, off, feet));
}

// 3.0.19-beta.38 (R-S3NQBF: in the 3D view the monsters' HP bars stood in the air over the hills hiding them): whether
// the ground lets the eye see a place - the way between them sampled, a ground point over it hides it
TEST(view3d_ground_hides_what_is_behind_a_hill) {
    const float eye[3] = {0, -14, 0}, monster[3] = {0, -8, 100};  // y down: the eye 14 up, the monster's head 8 up
    const auto flat = [](float, float) { return 0.0f; };
    CHECK(view3d::groundLetsSee(eye, monster, flat));
    const auto hill = [](float, float z) { return z > 40 && z < 60 ? -20.0f : 0.0f; };  // 20 up halfway
    CHECK(!view3d::groundLetsSee(eye, monster, hill));
    const auto low = [](float, float z) { return z > 40 && z < 60 ? -9.0f : 0.0f; };  // under the way there (11)
    CHECK(view3d::groundLetsSee(eye, monster, low));
    const auto atItsFeet = [](float, float z) { return z > 97 ? -10.0f : 0.0f; };  // right at it: its own ground
    CHECK(view3d::groundLetsSee(eye, monster, atItsFeet));
}

// 3.0.19-beta.39 (the owner's «делаем все по порядку»: the HP bars hidden behind the map's models too - a house, a
// castle's wall): whether a model's box stands between the eye and a place - the way going into its core (kHideShare of
// its half sizes) from outside, the place itself out of it (under a tree's crown, inside a house's box: not hidden)
TEST(view3d_model_box_hides_what_is_behind_it) {
    view3d::Box house;
    house.centre[0] = 0, house.centre[1] = -10, house.centre[2] = 50;
    house.half[0] = 10, house.half[1] = 10, house.half[2] = 10;
    const float eye[3] = {0, -14, 0};
    const float behind[3] = {0, -8, 100}, before[3] = {0, -8, 30}, inside[3] = {0, -8, 50};
    CHECK(view3d::boxHides(house, eye, behind));
    CHECK(!view3d::boxHides(house, eye, before));
    CHECK(!view3d::boxHides(house, eye, inside));
    const float beside[3] = {25, -8, 100};  // the way passes its side
    CHECK(!view3d::boxHides(house, eye, beside));
    const float eyeInside[3] = {0, -12, 50};  // the eye in it (a camera under a tree): nothing hidden by it
    CHECK(!view3d::boxHides(house, eyeInside, behind));
}

// 3.0.19-beta.39 (the owner's «делаем все по порядку»: from the eyes the character's own effects - Kyrie's barrier,
// Assumptio, the spheres round it - stood in the camera): an effect's draw at the eyes (its vertices' mean depth from
// them, 1 / rhw) left out - one of the character's nearer than kOwnEffectNear, anyone's nearer than kAnyEffectNear
TEST(view3d_effects_at_the_eyes_left_out) {
    struct V { float x, y, z, rhw; };
    const V barrier[4] = {
        {0, 0, 0.1f, 1 / 6.0f}, {1, 0, 0.1f, 1 / 8.0f}, {0, 1, 0.1f, 1 / 7.0f}, {1, 1, 0.1f, 1 / 9.0f}};
    const V bolt[4] = {
        {0, 0, 0.5f, 1 / 60.0f}, {1, 0, 0.5f, 1 / 61.0f}, {0, 1, 0.5f, 1 / 62.0f}, {1, 1, 0.5f, 1 / 63.0f}};
    CHECK(view3d::effectAtTheEyes(barrier, 4, sizeof(V), true));    // the character's, 7.5 away: out
    CHECK(!view3d::effectAtTheEyes(barrier, 4, sizeof(V), false));  // another's at 7.5: kept
    CHECK(!view3d::effectAtTheEyes(bolt, 4, sizeof(V), true));      // flying off, 61 away: kept
    const V face[3] = {{0, 0, 0.0f, 1 / 2.0f}, {1, 0, 0.0f, 1 / 3.0f}, {0, 1, 0.0f, 1 / 4.0f}};
    CHECK(view3d::effectAtTheEyes(face, 3, sizeof(V), false));  // anyone's at the very eyes: out
    const V behind[3] = {{0, 0, 0, -1.0f}, {1, 0, 0, -1.0f}, {0, 1, 0, -1.0f}};
    CHECK(!view3d::effectAtTheEyes(behind, 3, sizeof(V), true));  // no depth known: kept
}

// 3.0.20-beta.78 (R-SCCWB2 «кудато пропал урон», R-HZD6EP «нету цифр урона ... в 3д режиме, в 2д есть»): the game keeps
// its damage numbers, Miss, Critical and the target's cursor over everything by drawing them AT its near plane,
// wherever they stand (uaRO.exe FUN_00546C50, a render object's +0x8E: rhw 1 / 10 less 20 steps of 9e-6, a step more
// for its layer and for each clip of its frame) - and [view3d] near_fade, which dissolves what is right at the
// camera (3.0.20-beta.70), took every one of them for a surface at the eye. Known by that depth: every vertex on one
// of the game's own steps there; a sprite that only stands near the camera is not one
namespace {
struct TopV {
    float x, y, z, rhw;
    uint32_t diffuse, specular;
    float u, v;
};
float onTopRhw(int layer, int clip) {  // as the game works it out
    const float step = 9.0e-6f;
    return float(layer) * step + ((1.0f / 10.0f + float(clip) * step) - step * 20.0f);
}
std::vector<TopV> spriteQuad(float top, float bottom) {
    return {{0, 0, 0, top, 0, 0, 0, 0}, {9, 0, 0, top, 0, 0, 1, 0}, {0, 9, 0, bottom, 0, 0, 0, 1},
            {9, 9, 0, bottom, 0, 0, 1, 1}};
}
bool overAll(float top, float bottom) {
    const std::vector<TopV> q = spriteQuad(top, bottom);
    return view3d::overAll(q.data(), 4, sizeof(TopV));
}
}  // namespace

TEST(view3d_the_games_sprites_kept_over_everything_known_by_their_depth) {
    CHECK(near(1.0f / onTopRhw(0, 0), 10.018f, 1e-3f));  // a damage digit: 10.018 from the eye wherever it stands
    CHECK(overAll(onTopRhw(0, 0), onTopRhw(0, 0)));
    for (int layer = -3; layer <= 3; ++layer)  // an object's layer, a frame's clips
        for (int clip = 0; clip < 12; ++clip) CHECK(overAll(onTopRhw(layer, clip), onTopRhw(layer, clip)));
    CHECK(overAll(onTopRhw(-1, 0), onTopRhw(-1, 1)));  // two of its steps in a draw
    // a monster's sprite near the camera: dissolved as the walls are
    CHECK(!overAll(1.0f / 10.5f, 1.0f / 10.5f));
    CHECK(!overAll(1.0f / 12.0f, 1.0f / 12.0f));
    CHECK(!overAll(1.0f / 56.0f, 1.0f / 56.0f));
    // one that stands at a digit's own depth but between the game's steps (10.0184 from the eye), or past them
    CHECK(!overAll(onTopRhw(0, 0) + 0.4f * 9.0e-6f, onTopRhw(0, 0) + 0.4f * 9.0e-6f));
    CHECK(!overAll(onTopRhw(0, 0) - 30.0f * 9.0e-6f, onTopRhw(0, 0) - 30.0f * 9.0e-6f));
    CHECK(!overAll(1.0f / 9.5f, 1.0f / 9.5f));  // nearer than the near plane: the card cuts it
    CHECK(!overAll(onTopRhw(0, 0), 1.0f / 11.0f));  // a surface through that depth, its other end farther
    CHECK(!overAll(-onTopRhw(0, 0), -onTopRhw(0, 0)) && !overAll(0.0f, 0.0f));  // behind the eye, no depth
    const std::vector<TopV> digit = spriteQuad(onTopRhw(0, 0), onTopRhw(0, 0));
    CHECK(!view3d::overAll(nullptr, 4, sizeof(TopV)) && !view3d::overAll(digit.data(), 0, sizeof(TopV)));
    CHECK(!view3d::overAll(digit.data(), 4, 12));  // vertices with no rhw
    struct Wide {  // the ground's vertex kind (two texture coordinates): the same place for rhw
        TopV v;
        float u1, v1;
    };
    const Wide wide[3] = {{digit[0], 0, 0}, {digit[1], 0, 0}, {digit[2], 0, 0}};
    CHECK(view3d::overAll(wide, 3, sizeof(Wide)));
}

// 3.0.21-beta.12 (R-EV2ABB, the owner: «когда в 3д режиме я бью или ктото бьет мобов не видна анимация урона»): the
// game's step there is no constant - its camera's update (uaRO.exe 0x4FAE13) writes it each frame as 9e-6 x 300 / its
// camera's distance x sin(tilt) / sin(45): with the wheel's distance (546, 862 in the report) the digits stood
// between the 9e-6 steps, near_fade took them for a surface at the eye and dissolved them. Known by the step the game
// drew them with (read at the camera's build)
TEST(view3d_the_games_sprites_kept_over_everything_at_any_distance) {
    for (const float distance : {300.0f, 473.0f, 545.9f, 861.8f, 1000.0f, 150.0f}) {
        const float step = 9.0e-6f * (300.0f / distance);  // the game's tilt -45 in the 3D view
        int fixed = 0, known = 0, all = 0;
        for (int layer = -3; layer <= 3; ++layer)
            for (int clip = 0; clip < 12; ++clip) {
                const float rhw = float(layer) * step + ((1.0f / 10.0f + float(clip) * step) - step * 20.0f);
                const std::vector<TopV> q = spriteQuad(rhw, rhw);
                ++all;
                known += view3d::overAll(q.data(), 4, sizeof(TopV), step) ? 1 : 0;
                fixed += view3d::overAll(q.data(), 4, sizeof(TopV)) ? 1 : 0;
            }
        CHECK_EQ(known, all);  // every one, by the game's own step
        if (distance == 545.9f) CHECK(fixed < all / 4);  // by a 9e-6 step: R-EV2ABB's digits, most of them missed
    }
    // still not a sprite that stands near the camera, nor one between the steps
    const float step = 9.0e-6f * (300.0f / 545.9f);
    const std::vector<TopV> near10 = spriteQuad(1.0f / 10.5f, 1.0f / 10.5f);
    CHECK(!view3d::overAll(near10.data(), 4, sizeof(TopV), step));
    const float between = 1.0f / 10.0f - 20.4f * step;
    const std::vector<TopV> off = spriteQuad(between, between);
    CHECK(!view3d::overAll(off.data(), 4, sizeof(TopV), step));
    // a step the game cannot have (none read, a broken value): the constant one
    const std::vector<TopV> digit = spriteQuad(onTopRhw(0, 0), onTopRhw(0, 0));
    CHECK(view3d::overAll(digit.data(), 4, sizeof(TopV), 0.0f));
    CHECK(view3d::overAll(digit.data(), 4, sizeof(TopV), -1.0f));
}

TEST(view3d_what_dissolves_right_at_the_camera) {
    CHECK(view3d::nearFades(true, true, false, false));    // the world's draw in the 3D view
    CHECK(!view3d::nearFades(true, true, false, true));    // a damage number, Miss, the target's cursor: whole
    CHECK(!view3d::nearFades(true, true, true, false));    // the interface
    CHECK(!view3d::nearFades(true, false, false, false));  // the game's own view: as the game draws it
    CHECK(!view3d::nearFades(false, true, false, false));  // [view3d] near_fade off
}

// 3.0.19-beta.39 (the owner's «делаем все по порядку»: the character standing turned where the camera looks): the
// game's facing (actor + 0x38, degrees: 0 south, 90 east, 180 north - uaRO.exe's /bangbang, FUN_00567900) for the
// view's flat way, the nearest of the server's 8 directions (((int)angle + 180) / 45 & 7: 0 north, 2 west, 6 east);
// kept while the way is within kFaceKeep of the facing
TEST(view3d_character_faces_the_view) {
    view3d::Facing f;
    CHECK(view3d::faceToward(0.0f, 1.0f, 0.0f, f) && f.angle == 180.0f && f.dir == 0);    // north
    CHECK(view3d::faceToward(1.0f, 0.0f, 180.0f, f) && f.angle == 90.0f && f.dir == 6);   // east
    CHECK(view3d::faceToward(-1.0f, 0.0f, 180.0f, f) && f.angle == 270.0f && f.dir == 2); // west
    CHECK(view3d::faceToward(0.0f, -1.0f, 180.0f, f) && f.angle == 0.0f && f.dir == 4);   // south
    CHECK(view3d::faceToward(-0.7071f, 0.7071f, 0.0f, f) && f.angle == 225.0f && f.dir == 1);  // north-west
    const float k = 205.0f * 3.14159265f / 180.0f;  // 25 off north: within kFaceKeep, kept
    CHECK(!view3d::faceToward(std::sin(k), -std::cos(k), 180.0f, f));
    const float a = 215.0f * 3.14159265f / 180.0f;  // 35 off north: the next step (225)
    CHECK(view3d::faceToward(std::sin(a), -std::cos(a), 180.0f, f) && f.angle == 225.0f && f.dir == 1);
    CHECK(!view3d::faceToward(std::sin(a), -std::cos(a), 225.0f, f));  // already that way
    const float w = 10.0f * 3.14159265f / 180.0f;  // over the round: 10 degrees against 350
    CHECK(!view3d::faceToward(std::sin(w), -std::cos(w), 350.0f, f));
    CHECK(!view3d::faceToward(0.0f, 0.0f, 0.0f, f));  // no way
    CHECK(view3d::serverDir(180.0f) == 0 && view3d::serverDir(90.0f) == 6 && view3d::serverDir(315.0f) == 3);
}

// 3.0.19-beta.39: [view3d] face - standing, the character turned where the camera looks; on unless the file says 0
TEST(config_view3d_face_on_by_default) {
    CHECK(parseConfig("").view3dFace);
    CHECK(!parseConfig("[view3d]\nface = 0\n").view3dFace);
    const settings::IniSetting* row = settings::findSetting("view3d.face");
    CHECK(row != nullptr);
    if (row) CHECK(row->page == settings::Page::Game && settings::tokenOf(*row, parseConfig("")) == "1");
    CHECK(appliesNow("view3d.face"));
    CHECK(!liveUpdate(parseConfig(""), parseConfig("[view3d]\nface = 0\n")).next.view3dFace);
}

// 3.0.19-beta.41 (item 7 of the owner's «делаем все по порядку»: the free camera flew through the houses): its step
// kept kFreeGap off the models' boxes (nearer, the game's near plane cuts the wall open), axis by axis - along a wall
// it slides; out of a box it is in, and away from one, it goes
TEST(view3d_free_camera_kept_off_the_models) {
    view3d::Box house;
    house.centre[0] = 30.0f;
    house.half[0] = house.half[1] = house.half[2] = 5.0f;  // its face at x 25
    const std::vector<view3d::Box> boxes = {house};
    const float from[3] = {0, 0, 0};
    float to[3] = {20.0f, 0, 0};
    view3d::keepOffBoxes(from, to, boxes);
    CHECK(std::fabs(to[0] - (25.0f - view3d::kFreeGap)) < 0.01f && to[1] == 0.0f && to[2] == 0.0f);
    const float at[3] = {15.0f, 0, 0};
    float on[3] = {16.0f, 0, 3.0f};  // into it and aside: aside alone
    view3d::keepOffBoxes(at, on, boxes);
    CHECK(std::fabs(on[0] - 15.0f) < 0.01f && on[2] == 3.0f);
    float back[3] = {10.0f, 0, 0};  // away from it
    view3d::keepOffBoxes(at, back, boxes);
    CHECK(back[0] == 10.0f);
    const float inside[3] = {30.0f, 0, 0};
    float out[3] = {40.0f, 0, 0};  // out of the box it is in
    view3d::keepOffBoxes(inside, out, boxes);
    CHECK(out[0] == 40.0f);
    float free[3] = {20.0f, 0, 0};
    view3d::keepOffBoxes(from, free, {});
    CHECK(free[0] == 20.0f);
    float over[3] = {20.0f, -30.0f, 0};  // over its roof: up first, then on
    view3d::keepOffBoxes(from, over, boxes);
    CHECK(over[1] == -30.0f && std::fabs(over[0] - 15.0f) < 0.01f);  // x before y: stopped first, then up
}

// 3.0.19-beta.43 (R-RRGQ5S: in pay_dun00 the HP bars still showed through the cave's walls - the line of sight read
// the walk map's heights, a wall's cell there at the floor): the drawn ground's height from a cell's top face (its
// four corners, the game's triangles 0 1 2 and 1 3 2) and the cell at a place
TEST(view3d_drawn_ground_height_from_a_cell_face) {
    const float flat[4][3] = {{0, -5, 0}, {10, -5, 0}, {0, -5, 10}, {10, -5, 10}};
    float y = 0;
    CHECK(view3d::heightOnFace(flat, 3.0f, 7.0f, y) && std::fabs(y + 5.0f) < 1e-4f);
    const float slope[4][3] = {{0, 0, 0}, {10, -5, 0}, {0, 0, 10}, {10, -5, 10}};  // rising along x (y down)
    CHECK(view3d::heightOnFace(slope, 4.0f, 3.0f, y) && std::fabs(y + 2.0f) < 1e-4f);
    CHECK(view3d::heightOnFace(slope, 8.0f, 9.0f, y) && std::fabs(y + 4.0f) < 1e-4f);  // the other triangle
    CHECK(!view3d::heightOnFace(slope, 12.0f, 3.0f, y));                               // past its side
    int col = -1, row = -1;
    CHECK(view3d::cellOf(4, 6, 10.0f, -15.0f, 25.0f, false, col, row) && col == 0 && row == 5);
    CHECK(view3d::cellOf(4, 6, 10.0f, -15.0f, 25.0f, true, col, row) && col == 0 && row == 0);
    CHECK(view3d::cellOf(4, 6, 10.0f, 19.9f, -30.0f, false, col, row) && col == 3 && row == 0);
    CHECK(!view3d::cellOf(4, 6, 10.0f, 20.0f, 0.0f, false, col, row));  // off the map
    CHECK(!view3d::cellOf(4, 6, 0.0f, 0.0f, 0.0f, false, col, row));    // no ground
}

// 3.0.19-beta.45 (after R-RRGQ5S: the cameras read the walk map's heights too - a cave's walls at the floor there): the
// free camera's step kept out of the ground rising over the eye (a cave's rock wall) axis by axis - along it it
// slides; a low rise (a step, a slope) it goes up as before (overGround)
TEST(view3d_free_camera_kept_out_of_rock) {
    const auto cave = [](float x, float) { return x > 10.0f ? -33.0f : 0.0f; };  // y down: a wall's top 33 up past x 10
    const float from[3] = {5.0f, -20.0f, 0.0f};
    float to[3] = {12.0f, -20.0f, 3.0f};  // into the wall and aside: aside alone
    view3d::keepOverGround(from, to, cave);
    CHECK(to[0] == 5.0f && to[2] == 3.0f && to[1] == -20.0f);
    float back[3] = {2.0f, -20.0f, 0.0f};  // away from it
    view3d::keepOverGround(from, back, cave);
    CHECK(back[0] == 2.0f);
    const auto step = [](float x, float) { return x > 10.0f ? -21.0f : 0.0f; };  // 1 over the eye: within kFreeClimb
    float up[3] = {12.0f, -20.0f, 0.0f};
    view3d::keepOverGround(from, up, step);
    CHECK(up[0] == 12.0f);
    const auto unknown = [](float, float) { return std::numeric_limits<float>::quiet_NaN(); };
    float any[3] = {30.0f, -20.0f, 0.0f};
    view3d::keepOverGround(from, any, unknown);
    CHECK(any[0] == 30.0f);  // no ground known: free
    float high[3] = {12.0f, -40.0f, 0.0f};  // over the wall's top: free
    view3d::keepOverGround(from, high, cave);
    CHECK(high[0] == 12.0f && high[1] == -40.0f);
}

// 3.0.19-beta.54 (the owner: «может персонажа по центру поставить в 3д?»): behind, the eye straight back from the head
// and kCentreRise over it - the character in the middle, the crosshair over its head; [view3d] shoulder the old way
TEST(view3d_behind_centred_the_eye_straight_back_and_over_the_head) {
    const float feet[3] = {0.0f, 0.0f, 0.0f}, ahead[3] = {1.0f, 0.0f, 0.0f}, up[3] = {0.0f, -1.0f, 0.0f};
    float eye[3], target[3];
    view3d::place(view3d::Mode::Behind, feet, ahead, up, 0.0f, eye, target, 45.0f, false);
    CHECK(near(eye[0], -45.0f) && near(eye[2], 0.0f));
    CHECK(near(eye[1], -(view3d::kHeadHeight + view3d::kCentreRise)));  // y down
    CHECK(target[0] > eye[0] && near(target[1], eye[1]) && near(target[2], 0.0f));
    view3d::place(view3d::Mode::Behind, feet, ahead, up, 0.0f, eye, target, 45.0f, true);
    CHECK(near(std::fabs(eye[2]), view3d::kShoulder) && near(eye[1], -view3d::kHeadHeight));
}

// 3.0.19-beta.54 (the owner: «и чтобы с шифтом можно было крутить?»): Shift held - the camera round the character, its
// facing waits; let go - the look back where it was before Shift, along the shorter way round, over kOrbitBackMs
TEST(view3d_orbit_with_shift_turns_round_then_back) {
    view3d::Orbit o;
    view3d::Look look{10.0f, -5.0f};
    CHECK(!view3d::orbitStep(o, look, false, 0));  // no Shift: nothing waits
    CHECK(view3d::orbitStep(o, look, true, 10));
    look.yaw = 200.0f;  // the mouse turned the camera round
    look.pitch = 20.0f;
    CHECK(view3d::orbitStep(o, look, true, 50) && near(look.yaw, 200.0f));  // held: the mouse's own
    CHECK(view3d::orbitStep(o, look, false, 100));  // let go: on its way back
    CHECK(view3d::orbitStep(o, look, false, 100 + view3d::kOrbitBackMs / 2));
    CHECK(near(look.yaw, 285.0f) && near(look.pitch, 7.5f));  // halfway: 200 -> 370 (= 10), the shorter way
    CHECK(!view3d::orbitStep(o, look, false, 100 + view3d::kOrbitBackMs));
    CHECK(near(look.yaw, 10.0f) && near(look.pitch, -5.0f));
    CHECK(!view3d::orbitStep(o, look, false, 2000));  // done: the mouse's again
}

TEST(view3d_orbit_shift_again_on_the_way_back_keeps_where_it_was) {
    view3d::Orbit o;
    view3d::Look look{90.0f, 0.0f};
    view3d::orbitStep(o, look, true, 0);
    look.yaw = 180.0f;
    view3d::orbitStep(o, look, false, 100);
    view3d::orbitStep(o, look, false, 100 + view3d::kOrbitBackMs / 2);  // halfway back
    CHECK(view3d::orbitStep(o, look, true, 200));                       // Shift again: round from here
    look.yaw = 300.0f;
    view3d::orbitStep(o, look, false, 300);
    CHECK(!view3d::orbitStep(o, look, false, 300 + view3d::kOrbitBackMs));
    CHECK(near(look.yaw, 90.0f));  // back where it was before the first Shift
}

// 3.0.19-beta.54: [view3d] shoulder - off unless the file says 1; shown on «Гра», applied at once
TEST(config_view3d_shoulder_off_by_default) {
    CHECK(!parseConfig("").view3dShoulder);
    CHECK(parseConfig("[view3d]\nshoulder = 1\n").view3dShoulder);
    const settings::IniSetting* row = settings::findSetting("view3d.shoulder");
    CHECK(row != nullptr);
    if (row) CHECK(row->page == settings::Page::Game && settings::tokenOf(*row, parseConfig("")) == "0");
    CHECK(appliesNow("view3d.shoulder"));
    CHECK(liveUpdate(parseConfig(""), parseConfig("[view3d]\nshoulder = 1\n")).next.view3dShoulder);
}

// 3.0.20-beta.4 (stage 2b of «Модели нашим рендером»): [view3d] own_models - on «Гра», applied at once; 3.0.20-beta.15
// on unless the file says 0 (the owner's «делай все», stage 5; config_models_by_our_renderer_on_by_default)
TEST(config_view3d_own_models_switch) {
    CHECK(!parseConfig("[view3d]\nown_models = 0\n").view3dOwnModels);
    CHECK(parseConfig("[view3d]\nown_models = 1\n").view3dOwnModels);
    const settings::IniSetting* row = settings::findSetting("view3d.own_models");
    CHECK(row != nullptr);
    if (row) CHECK(row->page == settings::Page::Game && settings::tokenOf(*row, parseConfig("")) == "1");
    CHECK(appliesNow("view3d.own_models"));
    CHECK(!liveUpdate(parseConfig(""), parseConfig("[view3d]\nown_models = 0\n")).next.view3dOwnModels);
}

// 3.0.20-beta.49 (the owner's «делай 1-9», 3 - the 3D view's night sky and dawn): the sky's parts - stars and the
// moon at night, a warm glow along the horizon at dawn and dusk - each a switch of [view3d], on at first; the
// renderers give sky3d_ps and the water's reflection the parts as one number
TEST(config_view3d_sky_parts_on_by_default_and_live) {
    const EffectSettings e = parseConfig("").effects;
    CHECK(e.skyStars && e.skyMoon && e.skyDawn);
    CHECK_EQ(view3d::skyParts(true, true, true), 7);
    // 3.0.29-beta.6: the anime world's sky takes a bit none of the others has, and a float keeps all of them
    const int others = view3d::skyParts(true, true, true, view3d::Ranges::Low, true) | view3d::kPanoramaPart |
                       view3d::winterPart(1.0f) | view3d::kFirstStarPart | (255 << view3d::kFirstStarShift);
    CHECK_EQ(others & view3d::kAnimeSkyPart, 0);
    CHECK_EQ(int(float(others | view3d::kAnimeSkyPart)), others | view3d::kAnimeSkyPart);
    CHECK_EQ(view3d::skyParts(false, true, true), 6);
    CHECK_EQ(view3d::skyParts(true, false, false), 1);
    CHECK_EQ(view3d::skyParts(false, false, false), 0);
    const EffectSettings off = parseConfig("[view3d]\nstars = 0\nmoon = 0\ndawn = 0\n").effects;
    CHECK(!off.skyStars && !off.skyMoon && !off.skyDawn);
    for (const char* key : {"view3d.stars", "view3d.moon", "view3d.dawn"}) {
        const settings::IniSetting* row = settings::findSetting(key);
        CHECK(row != nullptr);
        if (row) CHECK(row->page == settings::Page::Game && row->control == settings::Control::Check);
        CHECK(appliesNow(key));
    }
    CHECK(!(parseConfig("").effects == parseConfig("[view3d]\nmoon = 0\n").effects));
}

// 3.0.20-beta.72 (the owner's check list, 5: «горизонт есть, но сделать бы его красивее», then «да, нужны
// подробности чтобы было красивее»): far ranges along the horizon in the 3D view's sky (shaders.cpp skyAlong) -
// which kind a map takes, and how the kind goes to the shaders with the sky's other parts
TEST(view3d_far_ranges_by_the_map) {
    using view3d::Ranges;
    // (wanted, outdoors, hung in the sky, the sea past its edges, sand, snow)
    CHECK(view3d::rangesFor(true, true, false, false, false, false) == Ranges::Mountains);
    CHECK(view3d::rangesFor(true, true, false, false, true, false) == Ranges::Dunes);
    CHECK(view3d::rangesFor(true, true, false, false, false, true) == Ranges::Snow);
    CHECK(view3d::rangesFor(true, true, false, true, false, false) == Ranges::Low);  // islands past the water
    CHECK(view3d::rangesFor(true, true, false, true, true, false) == Ranges::Low);   // a desert's coast: the sea's
    // none: switched off, under a roof, a map its makers hung in the sky (no land round it)
    CHECK(view3d::rangesFor(false, true, false, false, false, false) == Ranges::None);
    CHECK(view3d::rangesFor(true, false, false, false, false, false) == Ranges::None);
    CHECK(view3d::rangesFor(true, true, true, false, false, false) == Ranges::None);
    // the sky's parts: 16 with ranges, their kind in the next two bits; the old three as they were
    CHECK_EQ(view3d::skyParts(true, true, true, Ranges::None), 7);
    CHECK_EQ(view3d::skyParts(false, false, false, Ranges::Mountains), 16);
    CHECK_EQ(view3d::skyParts(true, false, true, Ranges::Dunes), 5 + 16 + 32);
    CHECK_EQ(view3d::skyParts(false, false, false, Ranges::Snow), 16 + 64);
    CHECK_EQ(view3d::skyParts(false, false, false, Ranges::Low), 16 + 96);
    // 3.0.27-beta.59 (F135): the water's sky with the land painted on the horizon in the ranges' place - none of them
    // mirrored in the sea, the other parts as they were
    CHECK_EQ(view3d::withoutRanges(view3d::skyParts(true, false, true, Ranges::Dunes, true)), 5 + 256);
    CHECK_EQ(view3d::withoutRanges(view3d::skyParts(true, true, true, Ranges::Low) | view3d::winterPart(1.0f)),
             7 | view3d::winterPart(1.0f));
    CHECK_EQ(view3d::withoutRanges(view3d::kPanoramaPart | 3), view3d::kPanoramaPart | 3);
    // the maps hung in the sky by their names (where the ground's file is not read to tell)
    CHECK(view3d::hungMap("yuno"));
    CHECK(view3d::hungMap("gonryun"));
    CHECK(!view3d::hungMap("prontera"));
    CHECK(!view3d::hungMap("yuno_fild01"));  // Yuno's fields lie on the ground
    CHECK(!view3d::hungMap(""));
}

// 3.0.22-beta.15 (the owner 19.11: «можно» - the sun moving with the time of day, setting behind the panorama's
// ridges): the 3D sky's sun - at 13:00 the map's own light, rising at 6:00 and setting at 20:00 a quarter turn either
// side of it, under the horizon by night, never a leap; the light's way by night the moon opposite it, at the map's
// way at 1:00; the sky's parts tell the shader the moon stands opposite the sun (256) while the sun moves
TEST(view3d_sky_sun_goes_round_the_day) {
    const float len = std::sqrt(0.5f * 0.5f + 0.707f * 0.707f + 0.5f * 0.5f);
    const float map[3] = {0.5f / len, -0.707f / len, 0.5f / len};  // the world's y down: -y up
    float s[3];
    view3d::skySun(-1, map, s);  // the day cycle off: the map's own light
    CHECK(s[0] == map[0] && s[1] == map[1] && s[2] == map[2]);
    view3d::skySun(13 * 60, map, s);  // noon: the map's way
    CHECK(std::fabs(s[0] - map[0]) < 0.02f && std::fabs(s[1] - map[1]) < 0.02f && std::fabs(s[2] - map[2]) < 0.02f);
    view3d::skySun(6 * 60, map, s);
    CHECK(std::fabs(s[1]) < 1e-3f);  // rising on the horizon
    view3d::skySun(20 * 60, map, s);
    CHECK(std::fabs(s[1]) < 1e-3f);  // setting on it
    float rise[3], set[3];
    view3d::skySun(6 * 60, map, rise);
    view3d::skySun(20 * 60, map, set);
    CHECK(rise[0] * set[0] + rise[2] * set[2] < -0.9f);  // on opposite sides
    view3d::skySun(0, map, s);
    CHECK(s[1] > 0.3f);  // under the horizon at midnight
    float before[3];
    view3d::skySun(1439, map, before);
    CHECK(std::fabs(before[0] - s[0]) + std::fabs(before[1] - s[1]) + std::fabs(before[2] - s[2]) < 0.02f);
    // the shaders' way of what gives the light (skyLightWay), the sun going by the clock: by night the moon opposite
    const auto light = [](const float way[3], bool moves) {
        return hlsl::Shader().skyLightWay({way[0], way[1], way[2]}, moves);
    };
    hlsl::float3 l = light(s, true);
    CHECK(l.x == -s[0] && l.y == -s[1] && l.z == -s[2] && l.y < 0.0f);
    CHECK(light(s, false).y == s[1]);  // standing still: as the map has it
    l = light(map, true);  // by day the sun itself
    CHECK(l.x == map[0] && l.y == map[1] && l.z == map[2]);
    view3d::skySun(60, map, s);
    l = light(s, true);  // 1:00: the moon where the map's light comes from
    CHECK(std::fabs(l.x - map[0]) < 0.02f && std::fabs(l.y - map[1]) < 0.02f && std::fabs(l.z - map[2]) < 0.02f);
    bool smooth = true;
    float a[3], b[3];
    for (int m = 0; m < 1440; ++m) {
        view3d::skySun(m, map, a);
        view3d::skySun((m + 1) % 1440, map, b);
        smooth = smooth && std::fabs(a[0] - b[0]) + std::fabs(a[1] - b[1]) + std::fabs(a[2] - b[2]) < 0.03f;
    }
    CHECK(smooth);
    const float none[3] = {0.0f, 0.0f, 0.0f};
    view3d::skySun(13 * 60, none, s);  // no light known: none moved
    CHECK(s[0] == 0.0f && s[1] == 0.0f && s[2] == 0.0f);
    CHECK_EQ(view3d::skyParts(true, true, true, view3d::Ranges::None, true), 7 | view3d::kSunMovesPart);
    CHECK_EQ(view3d::skyParts(true, true, true, view3d::Ranges::None, false), 7);
}

// 3.0.25-beta.46 (the owner 12.12 «делай 1,4,5,6» - the Christmas ideas' 5): the first star of the Holy Supper in the
// sky's parts - its bit and its place round the horizon in 256 steps from bit 14 up: 20 degrees on from where the sun
// sets (by the clock: its way at 20:00), from the map's own light with the sun still; none of the other parts' bits
TEST(view3d_first_star_low_over_where_the_sun_sets) {
    const float len = std::sqrt(2.0f);
    const float map[3] = {1.0f / len, -1.0f / len, 0.0f};  // the light from +x, 45 degrees up (the world's y down)
    const int still = view3d::firstStarPart(false, map);
    CHECK((still & view3d::kFirstStarPart) != 0);
    CHECK_EQ(still & (view3d::kFirstStarPart - 1), 0);  // the other parts' bits left to them
    CHECK_EQ(still >> view3d::kFirstStarShift, 14);  // 0 + 20 degrees: 14.2 of 256
    float set[3];
    view3d::skySun(20 * 60, map, set);  // by the clock: where it sets
    const int moving = view3d::firstStarPart(true, map);
    const int step = moving >> view3d::kFirstStarShift;
    CHECK(step >= 0 && step < 256);
    const float a = float(step) / 256.0f * 6.2831853f - 20.0f / 360.0f * 6.2831853f;  // back to the sunset's way
    CHECK(std::cos(a) * set[0] + std::sin(a) * set[2] > 0.999f * std::sqrt(set[0] * set[0] + set[2] * set[2]));
    CHECK_EQ(step, 78);  // the sun sets at +z here: 90 + 20 degrees
    const float none[3] = {0.0f, 0.0f, 0.0f};
    CHECK_EQ(view3d::firstStarPart(true, none), view3d::kFirstStarPart);  // no light known: step 0
    const float high[3] = {0.0f, -1.0f, 0.0f};
    CHECK_EQ(view3d::firstStarPart(false, high), view3d::kFirstStarPart);  // the light from straight up: step 0
    CHECK(view3d::firstStarPart(false, map) < (1 << 24));  // whole in the shader's float
    const float west[3] = {-1.0f / len, -1.0f / len, 0.0f};  // round the circle: 180 + 20 degrees, 142.2 of 256
    CHECK_EQ(view3d::firstStarPart(false, west) >> view3d::kFirstStarShift, 142);
}

// 3.0.22-beta.24 (the owner 19.11 «делай 1-4», 1 - the cinema camera): the free camera glides - it gathers speed and
// comes to rest gently; not smooth - at once, as before; [view3d] free_speed scales it
TEST(view3d_free_camera_glides_to_its_speed_and_comes_to_rest) {
    const float f[3] = {0, 0, 1}, right[3] = {1, 0, 0}, feet[3] = {0, 0, 0};
    float eye[3] = {0, -13, 0};
    view3d::Glide g;
    view3d::glideStep(eye, g, f, right, 1, 0, 0, 0.1f, false, 1.0f, true, feet);
    CHECK(g.v[2] > 0.0f && g.v[2] < view3d::kFreeSpeed * 0.5f);  // not at full speed at once
    for (int i = 0; i < 40; ++i) view3d::glideStep(eye, g, f, right, 1, 0, 0, 0.1f, false, 1.0f, true, feet);
    CHECK(std::fabs(g.v[2] - view3d::kFreeSpeed) < 0.5f);  // four seconds on: at its speed
    view3d::glideStep(eye, g, f, right, 0, 0, 0, 0.1f, false, 1.0f, true, feet);
    CHECK(g.v[2] > view3d::kFreeSpeed * 0.5f);  // the key let go: still moving
    for (int i = 0; i < 60; ++i) view3d::glideStep(eye, g, f, right, 0, 0, 0, 0.1f, false, 1.0f, true, feet);
    CHECK(g.v[0] == 0.0f && g.v[1] == 0.0f && g.v[2] == 0.0f);  // at rest
    const float z = eye[2];
    view3d::glideStep(eye, g, f, right, 0, 0, 0, 1.0f, false, 1.0f, true, feet);
    CHECK(eye[2] == z);
    view3d::Glide at;
    float sharp[3] = {0, -13, 0};
    view3d::glideStep(sharp, at, f, right, 1, 0, 0, 0.5f, false, 0.5f, false, feet);  // not smooth, half the speed
    CHECK(std::fabs(sharp[2] - view3d::kFreeSpeed * 0.5f * 0.5f) < 1e-3f);
    float far[3] = {0, -13, view3d::kFreeReach - 1.0f};
    view3d::Glide fast;
    view3d::glideStep(far, fast, f, right, 1, 0, 0, 1.0f, true, 1.0f, false, feet);
    const float d = std::sqrt(far[0] * far[0] + far[1] * far[1] + far[2] * far[2]);
    CHECK(d <= view3d::kFreeReach + 1e-2f);
}

TEST(view3d_free_look_eases_the_short_way_round) {
    view3d::Look shown{350.0f, 0.0f}, wanted{10.0f, 20.0f};
    view3d::easeLook(shown, wanted, 0.05f);
    CHECK((shown.yaw > 350.0f && shown.yaw < 360.0f) || shown.yaw < 10.0f);  // through north, not round
    CHECK(shown.pitch > 0.0f && shown.pitch < 20.0f);
    for (int i = 0; i < 60; ++i) view3d::easeLook(shown, wanted, 0.05f);
    CHECK(std::fabs(shown.yaw - 10.0f) < 0.05f && std::fabs(shown.pitch - 20.0f) < 0.05f);
}

TEST(view3d_flight_through_the_points) {
    std::vector<view3d::Waypoint> pts(2);
    pts[0].eye[0] = 0, pts[0].eye[2] = 0, pts[0].yaw = 350.0f, pts[0].pitch = 0.0f;
    pts[1].eye[0] = 0, pts[1].eye[2] = 200, pts[1].yaw = 10.0f, pts[1].pitch = -10.0f;
    const float speed = view3d::kFreeSpeed;
    const float whole = view3d::flightSeconds(pts, speed);
    CHECK(whole > 200.0f / speed && whole < 200.0f / speed * 1.5f);  // the steady pace plus its eased ends
    const view3d::FlightPose start = view3d::flightAt(pts, 0.0f, speed);
    CHECK(!start.done && std::fabs(start.eye[2]) < 1e-3f && std::fabs(start.yaw - 350.0f) < 1e-3f);
    const view3d::FlightPose mid = view3d::flightAt(pts, whole * 0.5f, speed);
    CHECK(std::fabs(mid.eye[2] - 100.0f) < 1.0f);                 // halfway at half the time (the ramps alike)
    CHECK(mid.yaw > 355.0f || mid.yaw < 5.0f);                     // the short way: through north
    const view3d::FlightPose early = view3d::flightAt(pts, whole * 0.1f, speed);
    CHECK(early.eye[2] > 0.0f && early.eye[2] < 200.0f * 0.1f);   // gathering speed: behind the steady pace
    const view3d::FlightPose end = view3d::flightAt(pts, whole + 1.0f, speed);
    CHECK(end.done && std::fabs(end.eye[2] - 200.0f) < 1e-3f && std::fabs(end.yaw - 10.0f) < 1e-3f);
    float last = -1.0f;  // the way only forward
    bool forward = true;
    for (int i = 0; i <= 50; ++i) {
        const float z = view3d::flightAt(pts, whole * float(i) / 50.0f, speed).eye[2];
        forward = forward && z >= last - 1e-3f;
        last = z;
    }
    CHECK(forward);
    std::vector<view3d::Waypoint> pan(2);  // a turn in place takes its time too
    pan[1].yaw = 90.0f;
    CHECK(view3d::flightSeconds(pan, speed) > 5.0f);
    std::vector<view3d::Waypoint> one(1);
    CHECK(view3d::flightSeconds(one, speed) == 0.0f && view3d::flightAt(one, 0.0f, speed).done);
    std::vector<view3d::Waypoint> three(3);  // through the middle point
    three[1].eye[0] = 100, three[2].eye[0] = 100, three[2].eye[2] = 100;
    bool through = false;
    const float t3 = view3d::flightSeconds(three, speed);
    for (int i = 0; i <= 200; ++i) {
        const view3d::FlightPose p = view3d::flightAt(three, t3 * float(i) / 200.0f, speed);
        through = through || (std::fabs(p.eye[0] - 100.0f) < 1.5f && std::fabs(p.eye[2]) < 1.5f);
    }
    CHECK(through);
}

// 3.0.22-beta.25 (the owner 19.11: «когда нажимаю паузу ... надо переводить полностью в режим старого клиента, с
// интерфейсом»): Pause's interface - every part of the driver's off, the rest of the settings as they are
TEST(config_classic_look_is_the_old_clients_interface) {
    Config c = parseConfig("[interface]\nminimap = 1\nwalk_mode = 1\nmouse_cell = 1\nwall_cell = 1\ncursor = light\n"
                           "[quality]\nrender_scale = 150\n[camera]\nindoor = 1\ntilt = lower\n");
    CHECK(c.newMinimap && c.chat && c.hotbar && c.statusWindow && c.character != CharacterLook::Off);  // the new one
    const Config old = classicLook(c);
    CHECK(!old.newMinimap && !old.chat && !old.hotbar && !old.itemsWindow && !old.statusWindow && !old.npcWindow);
    CHECK(old.character == CharacterLook::Off && old.buffs == BuffsLook::Off && old.mobHp == MobHp::Off);
    CHECK(!old.loginWindow && !old.charSelectWindow && !old.optionsWindow && !old.referenceWindow);
    CHECK(!old.walkMode && !old.arrowsWalk && !old.spaceAction && !old.mouseCell && !old.keyHints && !old.panelShow);
    CHECK(c.wallCell && !old.wallCell);  // 3.0.25-beta.3: the red cell over walls and water is the driver's too
    CHECK(old.cursorLook == CursorLook::Game && !old.cameraIndoor && old.cameraTilt == "game");
    CHECK(old.renderScale == 150 && old.effects == c.effects && old.fpsLimit == c.fpsLimit);  // the rest as it is
    CHECK(old.screenShake == c.screenShake && old.swearFilter == c.swearFilter);  // the game's own ways as they are
}

// 3.0.22-beta.30 (the owner's video session 20.11: «было первое лицо, становится вид из-за спины» after Pause, the
// camera turned elsewhere): Pause holds the 3D view - the view, the free camera, the game's camera fields it wrote,
// the world it was in - and Pause over on the same map brings it back the same; on another map it is asked anew
TEST(view3d_pause_holds_the_view_and_gives_it_back) {
    const float fields[6] = {124.7f, 124.7f, -45.0f, -45.0f, 671.0f, 671.0f};
    const view3d::Held none = view3d::hold(view3d::Mode::Off, false, 0x1000, fields);
    CHECK(!none.on);  // the game's own view: nothing to hold
    const view3d::Held h = view3d::hold(view3d::Mode::First, true, 0x1000, fields);
    CHECK(h.on && h.mode == view3d::Mode::First && h.free && h.world == 0x1000);
    CHECK(h.fields[0] == 124.7f && h.fields[4] == 671.0f && h.fields[5] == 671.0f);
    CHECK(view3d::resumesHeld(h, view3d::Mode::First, 0x1000));
    CHECK(!view3d::resumesHeld(h, view3d::Mode::First, 0x2000));   // another map's world: asked anew
    CHECK(!view3d::resumesHeld(h, view3d::Mode::Behind, 0x1000));  // another view asked meanwhile
    CHECK(!view3d::resumesHeld(none, view3d::Mode::First, 0x1000));
}

// 3.0.23-beta.8 (R-8R7XNK «полоску у моба видно за стеной», prontera: the 3D view's eye pressed into the city's brick
// wall, a monster past it): a wall's box - a thin, tall slab - with the eye in it hides what is out past it; a fat box
// with the eye in it (a tree's crown, a house's coarse box) still hides nothing
TEST(view3d_eye_in_a_thin_wall_hides_what_is_past_it) {
    view3d::Box wall;
    wall.centre[0] = 0, wall.centre[1] = -15, wall.centre[2] = 50;
    wall.half[0] = 20, wall.half[1] = 15, wall.half[2] = 2;  // 40 wide, 30 high, 4 thick
    const float eyeIn[3] = {0, -12, 49.5f}, past[3] = {0, -5, 80}, near[3] = {5, -5, 51};
    CHECK(view3d::boxHides(wall, eyeIn, past));
    CHECK(!view3d::boxHides(wall, eyeIn, near));  // in the wall's box too: not hidden by it
    view3d::Box crown;
    crown.centre[0] = 0, crown.centre[1] = -15, crown.centre[2] = 50;
    crown.half[0] = 10, crown.half[1] = 10, crown.half[2] = 10;
    CHECK(!view3d::boxHides(crown, eyeIn, past));
}

// 3.0.23-beta.9 (R-M9NN4J «отчет с полоской моба», prontera: a monster right behind a stone post, its bar over the
// post): the place inside a model's box but past its core - the way through the core - hidden; a place in the core (a
// monster inside a house's box) still not
TEST(view3d_place_past_a_posts_core_is_hidden) {
    view3d::Box post;
    post.centre[0] = 0, post.centre[1] = -15, post.centre[2] = 50;
    post.half[0] = 5, post.half[1] = 15, post.half[2] = 5;
    const float eye[3] = {0, -20, 0};
    const float justPast[3] = {0, -8, 54.5f};  // in the box (its margin), past its core (to 54)
    CHECK(view3d::boxHides(post, eye, justPast));
    const float inCore[3] = {0, -8, 50};
    CHECK(!view3d::boxHides(post, eye, inCore));
}

// 3.0.23-beta.10 (R-62VEPQ «полоска всеравно осталась»: a monster behind a round tower in prontera - the drawn models
// known by their own triangles have no box on the way, so nothing hid it): a triangle on the way hides the place,
// unless it is within kSolidNear of the place itself (the wall it leans on, its own side)
TEST(view3d_a_triangle_on_the_way_hides) {
    CHECK(view3d::solidHides(0.5f, 200.0f));
    CHECK(!view3d::solidHides(-1.0f, 200.0f));         // none met
    CHECK(!view3d::solidHides(0.996f, 200.0f));        // under a unit off the place: its own side
    CHECK(view3d::solidHides(0.985f, 200.0f));         // 3 units before it: the wall it stands right behind
    CHECK(view3d::solidHides(0.9f, 200.0f));           // 20 units before it
    CHECK(!view3d::solidHides(0.5f, 1.0f));            // a place right at the eye: nothing between
}

// 3.0.24-beta.115 (the 3D combat concept): Tab in the world's order (hitting first, then nearest); the locked one dies
// or goes -> «кто бьет»; kept off the screen while in the world and within the keep reach
TEST(tab_steps_the_order_round) {
    const std::vector<uint32_t> order{7, 3, 9};
    CHECK(view3d::tabNext(order, 7, 1) == 3);
    CHECK(view3d::tabNext(order, 9, 1) == 7);
    CHECK(view3d::tabNext(order, 7, -1) == 9);
    CHECK(view3d::tabNext({}, 7, 1) == 0);
}

TEST(tab_from_none_takes_the_first) {
    const std::vector<uint32_t> order{7, 3, 9};
    CHECK(view3d::tabNext(order, 0, 1) == 7);
    CHECK(view3d::tabNext(order, 42, 1) == 7);   // the locked one left the order: from its start
    CHECK(view3d::tabNext(order, 42, -1) == 9);
}

TEST(heir_is_nearest_hitting_or_none) {
    CHECK(view3d::lockAfter(5, false, {8, 4}) == 8);  // gone: the nearest hitting the character
    CHECK(view3d::lockAfter(5, false, {}) == 0);      // none hitting: no lock (no run to a far one)
    CHECK(view3d::lockAfter(0, false, {8}) == 0);     // nothing was locked: nothing taken
}

TEST(lock_kept_off_screen_until_gone_or_far) {
    CHECK(view3d::lockAfter(5, true, {8}) == 5);  // in the world and near: kept, on the screen or not
    CHECK(view3d::lockAfter(5, true, {}) == 5);
}

// 3.0.24-beta.115 (the 3D combat concept, the owner: «если мискликнул ... считать это обычным ударом. если монстр не
// закреплен то идти»; the catch zone «в кадре» - 6.4 % of the height round the crosshair)
TEST(left_press_on_aimed_locks_it) {
    CHECK(view3d::leftPressOf(5, 0, false) == view3d::Press::LockAndGame);
    CHECK(view3d::leftPressOf(5, 9, true) == view3d::Press::LockAndGame);  // another one aimed: it is locked now
}

TEST(left_press_off_with_lock_attacks_it) {
    CHECK(view3d::leftPressOf(0, 9, true) == view3d::Press::AttackLocked);
}

TEST(left_press_walks_without_lock) {
    CHECK(view3d::leftPressOf(0, 0, false) == view3d::Press::Game);
    CHECK(view3d::leftPressOf(0, 9, false) == view3d::Press::Game);  // the lock gone: the game's walk
}

TEST(catch_zone_takes_46px_at_720) {
    const float cx = 640, cy = 360, reach = view3d::kCatch * 720.0f;
    const std::vector<view3d::AimBox> near{{7, cx + 40, cy - 30, cx + 80, cy + 30}};  // its edge 40 px off
    const std::vector<view3d::AimBox> far{{8, cx + 50, cy - 30, cx + 90, cy + 30}};   // 50 px off
    CHECK(view3d::aimAt(near, cx, cy, reach, 0, reach).id == 7);
    CHECK(view3d::aimAt(far, cx, cy, reach, 0, reach).id == 0);
}

// 3.0.24-beta.116 (the 3D combat concept, the owner: «уголки или кольцо… выбор в настройках»): [view3d] crosshair
TEST(config_view3d_crosshair_corners_by_default) {
    CHECK(parseConfig("").view3dCrosshair == CrosshairStyle::Corners);
    CHECK(parseConfig("[view3d]\ncrosshair = ring\n").view3dCrosshair == CrosshairStyle::Ring);
    CHECK(std::string(settings::choiceToken("view3d.crosshair", int(CrosshairStyle::Ring))) == "ring");
    const settings::IniSetting* row = settings::findSetting("view3d.crosshair");
    CHECK(row != nullptr);
    CHECK(appliesNow("view3d.crosshair"));
    CHECK(liveUpdate(parseConfig(""), parseConfig("[view3d]\ncrosshair = ring\n")).next.view3dCrosshair ==
          CrosshairStyle::Ring);
}

// 3.0.24-beta.117 (the 3D combat concept: skills by themselves; by hand «Ctrl + клавиша умения»): the game's wait for
// a skill's target or place, begun by an F-key looking with no Ctrl - the controller's; with Ctrl - the game's own
TEST(ctrl_f_key_is_the_games) {
    CHECK(view3d::waitWayOf(true, true, 100) == view3d::WaitWay::Game);
}

TEST(f_key_ours_while_looking) {
    CHECK(view3d::waitWayOf(true, false, 100) == view3d::WaitWay::Auto);
    CHECK(view3d::waitWayOf(false, false, 100) == view3d::WaitWay::Game);  // Alt held: the free cursor's own way
    CHECK(view3d::waitWayOf(true, false, view3d::kWaitAfterKeyMs + 1) == view3d::WaitWay::Game);  // not that key's
}

// 3.0.24-beta.117 (the 3D combat concept: «за краем экрана к нему ведёт стрелка»): the locked one off the screen - an
// arrow at the left or right edge, lower the more it is behind, pointing its way
TEST(edge_none_on_screen) {
    CHECK(!view3d::edgeOf(0.0f, 10.0f, 35.0f, 1280, 720).has_value());  // straight ahead
    CHECK(!view3d::edgeOf(3.0f, 10.0f, 35.0f, 1280, 720).has_value());  // 17 degrees off: in the frame
}

TEST(edge_right) {
    const auto e = view3d::edgeOf(10.0f, 2.0f, 35.0f, 1280, 720);
    CHECK(e.has_value());
    if (e) {
        CHECK(std::fabs(e->x - (1280.0f - view3d::kEdgeMargin)) < 0.5f);
        CHECK(e->y >= 360.0f && e->y < 460.0f);       // near the middle's height: little behind
        CHECK(e->angle > 90.0f && e->angle < 135.0f);  // pointing right, a little down
    }
}

TEST(edge_left_behind) {
    const auto e = view3d::edgeOf(-5.0f, -10.0f, 35.0f, 1280, 720);
    CHECK(e.has_value());
    if (e) {
        CHECK(std::fabs(e->x - view3d::kEdgeMargin) < 0.5f);
        CHECK(e->y > 460.0f);                           // well behind: low on the edge
        CHECK(e->angle < -135.0f && e->angle >= -180.0f);  // pointing left and down
    }
}

// 3.0.24-beta.118 (the 3D combat concept, piles «как справа»): monsters in one cell drawn apart - evenly round the
// cell a third of a cell out (5/3 world units), by their ids' order from 45 degrees; one alone stays; eased
namespace {
float angleOf(const view3d::Offset& o) {
    float a = std::atan2(o.dz, o.dx) * 180.0f / 3.14159265f;
    return a < 0 ? a + 360.0f : a;
}
}  // namespace

TEST(fan_two_opposite) {
    const auto f = view3d::fanOf({{5, 10, 10}, {9, 10, 10}}, 5.0f / 3.0f);
    CHECK(f.size() == 2);
    const view3d::Offset a = f.at(5), b = f.at(9);
    CHECK(std::fabs(a.dx + b.dx) < 1e-4f && std::fabs(a.dz + b.dz) < 1e-4f);
    CHECK(std::fabs(std::hypot(a.dx, a.dz) - 5.0f / 3.0f) < 1e-4f);
    CHECK(std::fabs(angleOf(a) - 45.0f) < 0.01f);
}

TEST(fan_alone_no_offset) {
    const auto f = view3d::fanOf({{5, 10, 10}, {9, 11, 10}}, 5.0f / 3.0f);  // neighbours, not one cell
    CHECK(f.empty());
}

TEST(fan_three_120_apart) {
    const auto f = view3d::fanOf({{9, 3, 4}, {5, 3, 4}, {7, 3, 4}}, 1.0f);
    CHECK(f.size() == 3);
    CHECK(std::fabs(angleOf(f.at(5)) - 45.0f) < 0.01f);
    CHECK(std::fabs(angleOf(f.at(7)) - 165.0f) < 0.01f);
    CHECK(std::fabs(angleOf(f.at(9)) - 285.0f) < 0.01f);
}

TEST(fan_places_kept_by_id_order) {
    const auto two = view3d::fanOf({{9, 3, 4}, {5, 3, 4}}, 1.0f);
    const auto three = view3d::fanOf({{7, 3, 4}, {9, 3, 4}, {5, 3, 4}}, 1.0f);  // another comes, in any order
    CHECK(std::fabs(angleOf(two.at(5)) - angleOf(three.at(5))) < 0.01f);  // the first keeps its place
    CHECK(angleOf(three.at(5)) < angleOf(three.at(7)) && angleOf(three.at(7)) < angleOf(three.at(9)));  // no swaps
}

TEST(fan_ease_halfway) {
    const view3d::Offset half = view3d::easeTo({0, 0}, {1, 0}, 0.5f / view3d::kFanSpeed);
    CHECK(std::fabs(half.dx - 0.5f) < 1e-4f && std::fabs(half.dz) < 1e-4f);
    const view3d::Offset there = view3d::easeTo({0, 0}, {1, 0}, 1.0f);
    CHECK(there.dx == 1.0f && there.dz == 0.0f);  // no overshoot
}

// 3.0.24-beta.118 (the 3D combat concept, piles «как справа»): [view3d] fan - on unless the file says 0
TEST(config_view3d_fan_on_by_default) {
    CHECK(parseConfig("").view3dFan);
    CHECK(!parseConfig("[view3d]\nfan = 0\n").view3dFan);
    const settings::IniSetting* row = settings::findSetting("view3d.fan");
    CHECK(row != nullptr);
    if (row) CHECK(settings::tokenOf(*row, parseConfig("")) == "1");
    CHECK(appliesNow("view3d.fan"));
    CHECK(!liveUpdate(parseConfig(""), parseConfig("[view3d]\nfan = 0\n")).next.view3dFan);
}

// 3.0.24-beta.127 (the owner on .126: «мигает на скале», «трава которая впереди и на скале когда иду»; his own swings
// measured: the camera behind 45 from the character, and the grass's finer tufts thinned out 27-54 from the eye -
// round the character, where one looks): the grass counts its rings and their thinning from a point kGrassFromFeet
// from the feet toward the eye behind; from the eye itself from the eyes and in the free camera
TEST(view3d_the_grass_thins_out_from_by_the_character) {
    const float feet[3] = {100.0f, 0.0f, 200.0f};
    const float eye[3] = {100.0f, -30.0f, 245.0f};  // 45 behind, up
    float x = 0.0f, z = 0.0f;
    view3d::grassCentre(view3d::Mode::Behind, false, feet, eye, x, z);
    CHECK(std::fabs(x - 100.0f) < 1e-4f && std::fabs(z - (200.0f + view3d::kGrassFromFeet)) < 1e-4f);
    CHECK(view3d::kGrassFromFeet >= 10.0f && view3d::kGrassFromFeet <= 20.0f);
    // the character within a third of the first ring's full reach of it whatever way the camera swings round
    for (int a = 0; a < 360; a += 15) {
        const float r = 45.0f, rad = float(a) * 3.14159265f / 180.0f;
        const float e[3] = {feet[0] + r * std::sin(rad), -30.0f, feet[2] + r * std::cos(rad)};
        view3d::grassCentre(view3d::Mode::Behind, false, feet, e, x, z);
        CHECK(std::hypot(x - feet[0], z - feet[2]) <= view3d::kGrassFromFeet + 1e-3f);
    }
    const float near[3] = {100.0f, -10.0f, 208.0f};  // the wheel brought the camera in: the eye itself
    view3d::grassCentre(view3d::Mode::Behind, false, feet, near, x, z);
    CHECK(std::fabs(x - 100.0f) < 1e-4f && std::fabs(z - 208.0f) < 1e-4f);
    view3d::grassCentre(view3d::Mode::First, false, feet, eye, x, z);  // from the eyes: the eye
    CHECK(std::fabs(x - eye[0]) < 1e-4f && std::fabs(z - eye[2]) < 1e-4f);
    view3d::grassCentre(view3d::Mode::Behind, true, feet, eye, x, z);  // the free camera: the eye
    CHECK(std::fabs(x - eye[0]) < 1e-4f && std::fabs(z - eye[2]) < 1e-4f);
    view3d::grassCentre(view3d::Mode::Behind, false, feet, feet, x, z);  // on the feet: the feet
    CHECK(std::fabs(x - feet[0]) < 1e-4f && std::fabs(z - feet[2]) < 1e-4f);
}

// 3.0.24-beta.127 (the owner's own swings measured frame by frame: the picture's step 41, 105, 43 and -35, -153, -71
// pixels, a frame with none mid-swing - the mouse's moves come unevenly into the frames): the view behind and from the
// eyes follows the mouse's look over kLookFollow seconds ([view3d] mouse_smooth) - a frame's double step shared with
// the next, the turn whole in the end, the short way round
TEST(view3d_the_mouse_turn_is_followed_evenly) {
    CHECK(view3d::kLookFollow > 0.005f && view3d::kLookFollow < 0.02f);
    const float steps[] = {40, 40, 0, 80, 40, 40, 100, 0, 40};  // the mouse's turn each frame, degrees x 10
    view3d::Look wanted{0.0f, 0.0f}, shown{0.0f, 0.0f};
    float worst = 0.0f, last = 0.0f;
    for (const float s : steps) {
        wanted.yaw += s / 10.0f;
        const float before = shown.yaw;
        view3d::followLook(shown, wanted, 1.0f / 60.0f);
        const float step = shown.yaw - before;
        worst = std::max(worst, std::fabs(step - last));
        last = step;
    }
    CHECK(worst < 6.0f);  // the raw steps jump by 10 degrees a frame at worst
    for (int i = 0; i < 20; ++i) view3d::followLook(shown, wanted, 1.0f / 60.0f);
    CHECK(std::fabs(shown.yaw - wanted.yaw) < 0.01f);  // whole in the end
    view3d::Look a{355.0f, 0.0f}, b{5.0f, -10.0f};
    view3d::followLook(a, b, 1.0f / 60.0f);
    CHECK((a.yaw > 355.0f || a.yaw < 5.0f) && a.pitch < 0.0f && a.pitch > -10.0f);  // through north
}

// 3.0.25-beta.12 (the owner 9.12 «сделай» - the MCP check: after the 3D view, where it had looked south, the game's own
// camera stayed turned so, a house over the character): the 3D view's end turns the game's own camera back
TEST(view3d_end_turns_the_game_camera_back) {
    using Why = view3d::TurnBack::Why;
    // on the map it began on: the turn it had then - north, or the player's own (a building's turned by hand)
    view3d::TurnBack t = view3d::turnBack(0.0f, "prontera", "prontera", std::nullopt);
    CHECK(t.yaw == 0.0f && t.why == Why::Before);
    t = view3d::turnBack(52.0f, "prt_in", "prt_in", 45.0f);
    CHECK(t.yaw == 52.0f && t.why == Why::Before);
    // on another: the turn that map's start put - a building's 45, a map's own
    t = view3d::turnBack(0.0f, "prontera", "prt_in", 45.0f);
    CHECK(t.yaw == 45.0f && t.why == Why::MapStart);
    // 3.0.29-beta.68 (1.01: begun in alberta_in at 45, ended in Prontera - its streets at 45 till the next map):
    // outdoors the start's too, north - whatever the turn before the view
    t = view3d::turnBack(45.0f, "alberta_in", "prontera", 0.0f);
    CHECK(t.yaw == 0.0f && t.why == Why::MapStart);
    t = view3d::turnBack(310.0f, "prontera", "prt_fild08", std::nullopt);
    CHECK(t.yaw == 0.0f && t.why == Why::Launch);
    // nothing known of it (not a number): the map start's, else the game's launch turn - north
    t = view3d::turnBack(std::nanf(""), "prontera", "prontera", std::nullopt);
    CHECK(t.yaw == 0.0f && t.why == Why::Launch);
    t = view3d::turnBack(std::nanf(""), "prontera", "prt_in", 45.0f);
    CHECK(t.yaw == 45.0f && t.why == Why::MapStart);
}

// 3.0.29-beta.18 (the survey 30.12, 1): the overcast sky's part and its horizon
TEST(view3d_overcast_sky) {
    CHECK(view3d::overcastPart(0.0f) == 0);
    const int whole = view3d::overcastPart(1.0f);
    CHECK_EQ(whole, 255 << 14);
    CHECK((whole & (view3d::kFirstStarPart | view3d::kAnimeSkyPart)) == 0);
    const int all = whole | view3d::kAnimeSkyPart | 8191;
    CHECK(uint32_t(float(all) + 0.5f) == uint32_t(all));  // a float carries it whole
    const view3d::Sky clear = view3d::skyOf(0.0f, false), rain = view3d::skyOf(0.0f, false, 1.0f);
    const view3d::Sky nif = view3d::skyOf(0.0f, false, 1.0f, true), night = view3d::skyOf(1.0f, false, 1.0f);
    CHECK(rain.horizon[2] - rain.horizon[0] < clear.horizon[2] - clear.horizon[0]);  // greyer
    CHECK(rain.horizon[1] < clear.horizon[1] && nif.horizon[1] < rain.horizon[1] && night.horizon[1] < 0.11f);
    CHECK(view3d::skyOf(0.0f, true, 1.0f).horizon[0] == view3d::skyOf(0.0f, true).horizon[0]);  // no rain in a cave
}
