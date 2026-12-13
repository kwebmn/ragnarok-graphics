// 3.0.11-beta.197 (the tester: «візуальний баг ассумптіо + енжел вінгс на топ голові» - a white square round the
// head): an HD copy keeps its edge's colour under its see-through texels; a draw adding it with the source's factor one
// (its alpha unused) takes its colour times its alpha - as the game's own picture, black there, would add
#include "core/ai_copy_blend.hpp"
#include "core/d3d7.hpp"
#include "core/sprite_exe.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(ai_copy_blend_colour_times_alpha_when_added_by_one) {
    CHECK(aicopy::colourTimesAlpha(true, true, d3d7::BLEND_ONE));
    CHECK(!aicopy::colourTimesAlpha(false, true, d3d7::BLEND_ONE));         // the game's own picture: black there
    CHECK(!aicopy::colourTimesAlpha(true, false, d3d7::BLEND_ONE));         // not blended: no see-through to show
    CHECK(!aicopy::colourTimesAlpha(true, true, d3d7::BLEND_SRCALPHA));     // its alpha already takes it
    CHECK(!aicopy::colourTimesAlpha(true, true, d3d7::BLEND_ZERO));
}

// 3.0.19-beta.5 (R-P75FMG, the beta tester: «знову асумптіо квадратом навколо персонажа»): under Assumptio the game
// draws the character's body and head a second time, a little larger and pulsing, added as light (uaRO.exe 0x545b40:
// actor flag 8 at +0xD4 set by effect 375, the quad through 0x547e20 with mode 5 = source alpha, destination one) -
// that pass takes the game's own picture of the frame, not its HD copy; the frame drawn as usual keeps the copy
TEST(ai_copy_actor_frame_added_as_light_takes_the_game_picture) {
    using S = sprite_exe::Source;
    CHECK(aicopy::gameOwnWhenAdded(uint8_t(S::Player), false, true, d3d7::BLEND_ONE));
    CHECK(aicopy::gameOwnWhenAdded(uint8_t(S::Monster), false, true, d3d7::BLEND_ONE));  // an MVP under Assumptio
    CHECK(aicopy::gameOwnWhenAdded(uint8_t(S::Npc), false, true, d3d7::BLEND_ONE));
    CHECK(!aicopy::gameOwnWhenAdded(uint8_t(S::Player), false, true, d3d7::BLEND_INVSRCALPHA));  // as usual: its copy
    CHECK(!aicopy::gameOwnWhenAdded(uint8_t(S::Effect), false, true, d3d7::BLEND_ONE));  // a skill's sprite: its own
    CHECK(!aicopy::gameOwnWhenAdded(uint8_t(S::Item), false, true, d3d7::BLEND_ONE));
    CHECK(!aicopy::gameOwnWhenAdded(uint8_t(S::Unknown), false, true, d3d7::BLEND_ONE));
    CHECK(!aicopy::gameOwnWhenAdded(uint8_t(S::Player), true, true, d3d7::BLEND_ONE));  // the interface
    CHECK(!aicopy::gameOwnWhenAdded(uint8_t(S::Player), false, false, d3d7::BLEND_ONE));  // not blended
}

// 3.0.26-beta.19 (the owner 14.12: «у снайпера под асумтио на картах со снегом не видно асумтио»; the desktop check
// 14.12 on prt_fild08 - the halo plain on the grass, gone on the winter's snow: light added to white stays white): an
// actor's frame added as light where the winter's snow lies is laid over as gold ([effects] season_halo)
TEST(ai_copy_actor_halo_turns_gold_where_the_snow_lies) {
    using S = sprite_exe::Source;
    CHECK(aicopy::goldOnSnow(true, true, uint8_t(S::Player), false, true, d3d7::BLEND_ONE));
    CHECK(aicopy::goldOnSnow(true, true, uint8_t(S::Monster), false, true, d3d7::BLEND_ONE));
    CHECK(!aicopy::goldOnSnow(true, false, uint8_t(S::Player), false, true, d3d7::BLEND_ONE));  // no snow: the game's
    CHECK(!aicopy::goldOnSnow(false, true, uint8_t(S::Player), false, true, d3d7::BLEND_ONE));  // the box off
    CHECK(!aicopy::goldOnSnow(true, true, uint8_t(S::Effect), false, true, d3d7::BLEND_ONE));   // a skill's light
    CHECK(!aicopy::goldOnSnow(true, true, uint8_t(S::Player), false, true, d3d7::BLEND_INVSRCALPHA));  // the body
    CHECK(!aicopy::goldOnSnow(true, true, uint8_t(S::Player), true, true, d3d7::BLEND_ONE));    // the interface
}

// laid over the winter's white the gold shows, where the light added to it would not; none where no light is added
TEST(ai_copy_halo_on_snow_shows_on_white) {
    const float snow[3] = {0.93f, 0.94f, 0.97f};
    const auto over = [&](const aicopy::Halo& h, int k) { return h.rgb[k] * h.a + snow[k] * (1.0f - h.a); };
    const float rim[3] = {0.85f, 0.82f, 0.7f};  // the halo's rim as the game adds it (its picture times its alpha)
    const aicopy::Halo h = aicopy::haloOnSnow(rim);
    CHECK(h.a > 0.6f);
    CHECK(snow[2] - over(h, 2) > 0.25f);  // the blue down: gold on the white
    CHECK(over(h, 0) > 0.9f);             // still bright
    const float none[3] = {0.0f, 0.0f, 0.0f};
    CHECK(aicopy::haloOnSnow(none).a == 0.0f);  // its see-through texels leave the snow as it is
    const float faint[3] = {0.2f, 0.2f, 0.2f};
    CHECK(aicopy::haloOnSnow(faint).a < h.a);  // its pulse kept: fainter light, less gold
    const float blinding[3] = {3.0f, 3.0f, 3.0f};
    CHECK(aicopy::haloOnSnow(blinding).a <= 1.0f);
}
