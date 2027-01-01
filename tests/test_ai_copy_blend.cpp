// 3.0.11-beta.197 (the tester: «візуальний баг ассумптіо + енжел вінгс на топ голові» - a white square round the
// head): an HD copy keeps its edge's colour under its see-through texels; a draw adding it with the source's factor one
// (its alpha unused) takes its colour times its alpha - as the game's own picture, black there, would add
#include "core/ai_copy_blend.hpp"
#include "core/d3d7.hpp"
#include "core/sprite_exe.hpp"
#include "shader_text.hpp"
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
// actor's frame added as light where the winter's snow lies is laid over in colour ([effects] season_halo; gold - light
// blue in 3.0.26-beta.22 alone)
TEST(ai_copy_actor_halo_is_coloured_where_the_snow_lies) {
    using S = sprite_exe::Source;
    CHECK(aicopy::tintOnSnow(true, true, uint8_t(S::Player), false, true, d3d7::BLEND_ONE));
    CHECK(aicopy::tintOnSnow(true, true, uint8_t(S::Monster), false, true, d3d7::BLEND_ONE));
    CHECK(!aicopy::tintOnSnow(true, false, uint8_t(S::Player), false, true, d3d7::BLEND_ONE));  // no snow: the game's
    CHECK(!aicopy::tintOnSnow(false, true, uint8_t(S::Player), false, true, d3d7::BLEND_ONE));  // the box off
    CHECK(!aicopy::tintOnSnow(true, true, uint8_t(S::Effect), false, true, d3d7::BLEND_ONE));   // a skill's light
    CHECK(!aicopy::tintOnSnow(true, true, uint8_t(S::Player), false, true, d3d7::BLEND_INVSRCALPHA));  // the body
    CHECK(!aicopy::tintOnSnow(true, true, uint8_t(S::Player), true, true, d3d7::BLEND_ONE));    // the interface
}

// laid over the winter's white the gold shows, where the light added to it would not; none where no light is added
TEST(ai_copy_halo_on_snow_shows_on_white) {
    hlsl::Shader s;
    const hlsl::float3 snow(0.93f, 0.94f, 0.97f);
    // the halo's rim as the game adds it (its picture times its alpha)
    const hlsl::float4 h = s.haloOnSnow({0.85f, 0.82f, 0.7f});
    const hlsl::float3 over = h.sw<0, 1, 2>() * h.w + snow * (1.0f - h.w);
    CHECK(h.w > 0.6f);
    CHECK(snow.z - over.z > 0.25f);  // the blue down: gold on the white
    CHECK(over.x > 0.9f);            // still bright
    CHECK(s.haloOnSnow({0.0f, 0.0f, 0.0f}).w == 0.0f);  // its see-through texels leave the snow as it is
    CHECK(s.haloOnSnow({0.2f, 0.2f, 0.2f}).w < h.w);    // its pulse kept: fainter light, less gold
    CHECK(s.haloOnSnow({3.0f, 3.0f, 3.0f}).w <= 1.0f);
    // 3.0.26-beta.23 (the owner 14.12, after beta.22's light blue seen: «хотя давай золотой на снегу», «синий не
    // очень»): gold
    CHECK(h.x == 1.0f && h.y == 0.82f && h.z == 0.38f);
}
