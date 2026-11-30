// 3.0.24-beta.116 (the 3D combat concept, the owner on the lock's marks: «вроде нормально»): the game's ring cursor
// (cursors.spr frame 23) under the locked monster's feet, its gem (frame 6) bobbing over its head
#include <array>
#include <cmath>

#include "core/cursor_art.hpp"
#include "core/lock_marks.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(marks_ring_under_the_box) {
    const lockmarks::Place p = lockmarks::placeOf({100, 50, 140, 130}, 0.0);
    CHECK(std::fabs(p.ringW - 50.0f) < 0.01f);  // the box 1.25 wide
    CHECK(std::fabs(p.ringH - 50.0f * 20.0f / 35.0f) < 0.01f);
    CHECK(std::fabs(p.ringX - 120.0f) < 0.01f && std::fabs(p.ringY - 128.0f) < 0.01f);  // at its feet
    const lockmarks::Place small = lockmarks::placeOf({100, 50, 110, 70}, 0.0);
    CHECK(std::fabs(small.ringW - 40.0f) < 0.01f);  // 40 at least
}

TEST(marks_gem_bobs_three_px) {
    const lockmarks::Place a = lockmarks::placeOf({100, 50, 140, 130}, 0.0);
    CHECK(std::fabs(a.gemX - 120.0f) < 0.01f && std::fabs(a.gemY - 30.0f) < 0.01f);  // 20 over the head
    CHECK(std::fabs(a.gemW - 28.0f) < 0.01f && std::fabs(a.gemH - 20.0f) < 0.01f);    // frame 6 doubled
    const lockmarks::Place up = lockmarks::placeOf({100, 50, 140, 130}, 1.0 / 6.0);    // a quarter of 1.5 Hz
    CHECK(std::fabs(up.gemY - 27.0f) < 0.01f);
}

TEST(marks_tinted_red) {
    spr::Image d;
    d.width = 3;
    d.height = 1;
    d.rgba = {250, 250, 250, 255, 20, 20, 20, 255, 0, 0, 0, 0};  // pale, dark, clear
    const panel::Picture p = cursorart::tinted(d, cursorart::Hold::Locked);
    CHECK(p.width == 3 && p.height == 1);
    CHECK(((p.px[0] >> 16) & 0xFF) > 220 && ((p.px[0] >> 8) & 0xFF) < 100);  // red
    CHECK((p.px[1] & 0xFFFFFF) == 0x181E34);                                  // the rim
    CHECK(p.px[2] == 0);
}
