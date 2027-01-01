#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>

#include "core/config.hpp"
#include "core/effect_costs.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(effect_costs_read_back_what_was_written) {
    effect_costs::Costs c{{"ao", 0.42}, {"floor", 1.25}};
    const effect_costs::Costs back = effect_costs::parse(effect_costs::format(c) + "junk\nshafts -3\n");
    CHECK(back.size() == 2 && back.at("floor") > 1.24 && back.at("floor") < 1.26);
    CHECK(effect_costs::costOf(back, "effects.ao") > 0.41);
    CHECK(effect_costs::costOf(back, "shafts") < 0);    // not measured
    CHECK(effect_costs::costOf(back, "torch_flame") < 0);  // not one of them
}

TEST(effect_costs_drop_the_costliest_first) {
    // 0.76, [frames] keep_fps: the costliest measured; without measures the usual order; a dropped one once.
    EffectSettings e;
    e.ao = true;
    const effect_costs::Costs c{{"ao", 0.9}, {"floor", 0.6}, {"mist", 0.01}};
    CHECK(effect_costs::pickToDrop(e, c, {}) == "ao");
    CHECK(effect_costs::pickToDrop(e, c, {"ao"}) == "floor_reflections");
    CHECK(effect_costs::pickToDrop(e, {}, {}) == "floor_reflections");
    effect_costs::drop(e, "floor_reflections");
    CHECK(!e.floorReflections);
    CHECK(effect_costs::pickToDrop(e, {}, {}) == "ao");  // the usual order's next
    EffectSettings none = effectsOff();
    CHECK(effect_costs::pickToDrop(none, c, {}).empty());
}

TEST(effect_costs_keep_fps_drops_the_worlds_extras) {
    // 2.5.16: the materials, the relief, the characters' light... are drawn inside the world's draws - no pass of their
    // own to time, so keep_fps never turned them off (R-DUMAMX, an HD 6570: the world 40-50 ms a frame, the passes a
    // few). With the world timed: a pass worth a millisecond first; then they, the usually costliest first; then the
    // cheap passes. Without (Direct3D 12): the passes as before, then they.
    EffectSettings e = effectsOff();
    e.materials = e.relief = e.spriteLight = e.ao = e.glow = true;
    const effect_costs::Costs cheap{{"ao", 0.45}, {"glow", 0.3}, {"world", 41.0}};
    CHECK(effect_costs::pickToDrop(e, cheap, {}) == "materials");
    CHECK(effect_costs::pickToDrop(e, cheap, {"materials"}) == "relief");
    CHECK(effect_costs::pickToDrop(e, cheap, {"materials", "relief"}) == "sprite_light");
    CHECK(effect_costs::pickToDrop(e, cheap, {"materials", "relief", "sprite_light"}) == "ao");  // then the passes
    const effect_costs::Costs dear{{"ao", 4.8}, {"glow", 0.3}, {"world", 41.0}};
    CHECK(effect_costs::pickToDrop(e, dear, {}) == "ao");  // a millisecond's pass before the extras
    const effect_costs::Costs untimed{{"ao", 0.45}, {"glow", 0.3}};  // Direct3D 12: no world's time
    CHECK(effect_costs::pickToDrop(e, untimed, {}) == "ao");
    CHECK(effect_costs::pickToDrop(e, untimed, {"ao", "glow"}) == "materials");  // the passes gone: the extras
    effect_costs::drop(e, "effects.materials");
    CHECK(!e.materials);
    CHECK(effect_costs::costOf(dear, "effects.relief") < 0);  // not measured on its own
}

// 3.0.29-beta.61: Direct3D 11's list has each of Direct3D 12's passes by the same key, every one with its words (the
// drawn world had none: «(null) 0.27 ms» in the log)
TEST(effect_costs_direct3d_11_names_the_same_passes) {
    for (const effect_costs::TimedPass& p : effect_costs::kTimedPasses11) CHECK(*p.key && *p.words);
    for (const effect_costs::TimedPass& p : effect_costs::kTimedPasses) {
        int found = 0;
        for (const effect_costs::TimedPass& q : effect_costs::kTimedPasses11) found += std::string(q.key) == p.key;
        CHECK_EQ(found, 1);
    }
}

TEST(effect_costs_every_timed_pass_has_a_switch) {
    // keep_fps can turn off whatever the renderer times: a pass with no switch of its own stays however costly;
    // 3.0.24-beta.53: one whose time is another's (the water's later runs) has that one's
    size_t at = 0;
    for (const effect_costs::TimedPass& p : effect_costs::kTimedPasses) {
        const size_t i = at++;
        if (effect_costs::timedInto(i) != i) continue;
        bool found = false;
        for (const settings::IniSetting& s : settings::iniSettings())
            if (std::string(s.section) == "effects" && effect_costs::passOf(s.key) == p.key) found = true;
        if (!found) std::printf("  no switch for the pass %s\n", p.key);
        CHECK(found);
    }
}

TEST(effect_costs_keep_fps_blames_the_card_only_when_it_is_the_card) {
    // 2.2.2: a window under 90 % of the frames wanted is the card's fault only when its own work fills the frame
    // (85 % of the frame's time at that rate) - a game slow for the processor's part keeps its effects
    CHECK(effect_costs::slowForCard(45.0, 60, 15.5));   // 15.5 ms of 16.7: the card
    CHECK(!effect_costs::slowForCard(45.0, 60, 7.0));   // the card idles half the frame: the processor
    CHECK(!effect_costs::slowForCard(58.0, 60, 16.5));  // 58 is not slow (54 is)
    CHECK(effect_costs::slowForCard(45.0, 60, -1.0));   // nothing measured: by the frames alone, as before
    CHECK(!effect_costs::slowForCard(70.0, 60, -1.0));
}

TEST(effect_costs_keep_fps_leaves_what_the_player_turned_on) {
    // 3.0.4-beta.11 (R-EQDYNE «нету травы»: the grass turned on in the console at 23:00, off by keep_fps at 23:01): the
    // switches turned on by hand while the game runs - keep_fps passes them by
    EffectSettings was, now;
    was.grass = false;
    now.grass = true;
    was.ao = now.ao = true;           // on before and after: not the player's doing now
    was.bloom = true;
    now.bloom = false;                // turned off: nothing to keep
    was.materials = false;
    now.materials = true;             // the world's extras count too
    const std::vector<std::string> on = effect_costs::turnedOn(was, now);
    CHECK_EQ(on.size(), size_t(2));
    CHECK(std::find(on.begin(), on.end(), "grass") != on.end());
    CHECK(std::find(on.begin(), on.end(), "materials") != on.end());
    CHECK(effect_costs::turnedOn(now, now).empty());
}

TEST(effect_costs_keep_fps_thins_the_grass_first_and_turns_it_off_last) {
    // 3.0.4-beta.35 (the user: «у людей отключается трава на слабых видеокартах»; R-EQDYNE, a Radeon 780M: the grass
    // 4.94 ms, the costliest, went first): keep_fps thins the grass (its roots on every second row - half its work),
    // then turns the others off by their cost, the grass itself last
    EffectSettings e = effectsOff();
    e.grass = e.ao = e.glow = true;
    const effect_costs::Costs c{{"grass", 4.94}, {"ao", 1.71}, {"glow", 0.85}};
    CHECK(effect_costs::pickToDrop(e, c, {}) == "grass_thin");
    effect_costs::drop(e, "grass_thin");
    CHECK(e.grass && e.grassThin);
    CHECK(effect_costs::pickToDrop(e, c, {"grass_thin"}) == "ao");  // then the costliest of the others
    CHECK(effect_costs::pickToDrop(e, c, {"grass_thin", "ao"}) == "glow");
    CHECK(effect_costs::pickToDrop(e, c, {"grass_thin", "ao", "glow"}) == "grass");  // the grass last
    EffectSettings cheap = effectsOff();  // a little grass: the others first, it thinned once they are gone
    cheap.grass = cheap.ao = true;
    const effect_costs::Costs little{{"grass", 0.4}, {"ao", 1.2}};
    CHECK(effect_costs::pickToDrop(cheap, little, {}) == "ao");
    CHECK(effect_costs::pickToDrop(cheap, little, {"ao"}) == "grass_thin");
    CHECK(effect_costs::pickToDrop(e, {}, {}) == "ao");  // unmeasured: the usual order, the grass still last
    EffectSettings own = e;  // turned on by hand in this game: left whole
    own.grassThin = false;
    CHECK(effect_costs::pickToDrop(own, c, {"grass"}) == "ao");
    CHECK(effect_costs::pickToDrop(own, c, {"grass", "ao", "glow"}).empty());
}

TEST(effect_costs_keep_fps_turns_the_grass_off_first_when_the_others_cannot_make_up_the_frame) {
    // 3.0.5-beta.3 (R-UQKHFX, a Radeon 610M: the grass 20 ms, thinned, of a 45 frames' frame - keep_fps two and a half
    // minutes at 15-26 frames turning 15 others off before it; the user: «делай», what was turned on by hand stays)
    EffectSettings e = effectsOff();
    e.grass = e.grassThin = e.ao = e.weather = e.motes = e.shafts = e.bloom = e.grade = true;
    const effect_costs::Costs c{{"grass", 20.0}, {"ao", 4.6}, {"weather", 2.8}, {"shafts", 2.4}, {"bloom", 1.6},
                                {"grade", 1.3}};
    // the others it may turn off: 12.7 ms together (the motes and the weather one pass)
    CHECK(std::abs(effect_costs::othersCost(e, c, {"grass"}) - 12.7) < 1e-9);
    CHECK(effect_costs::pickToDrop(e, c, {}, 26.0) == "grass");  // the card 26 ms over: the others cannot make it up
    CHECK(effect_costs::pickToDrop(e, c, {}, 5.0) == "ao");      // they can: the grass last, as before
    CHECK(effect_costs::pickToDrop(e, c, {}) == "ao");           // the card's time unknown: as before
    CHECK(effect_costs::pickToDrop(e, c, {"grass"}, 26.0) == "ao");  // the grass turned on by hand: never
    EffectSettings whole = e;  // not thinned yet: thinned first all the same
    whole.grassThin = false;
    CHECK(effect_costs::pickToDrop(whole, c, {}, 26.0) == "grass_thin");
}

// 3.0.19-beta.25 (R-GD8UMS: keep_fps 100 with vsync on a 60 Hz screen - never reached, the effects turned off one by
// one, the game at the screen's 60 all along): the frame rate keep_fps holds the game to - the least of it, the frame
// limit (0: none) and, with vsync, the screen's refresh (0: not known); 0: keep_fps off
TEST(effect_costs_keep_fps_aims_no_higher_than_the_game_can_go) {
    CHECK(effect_costs::keepTarget(100, 100, true, 60) == 60);   // the screen's 60 with vsync
    CHECK(effect_costs::keepTarget(100, 100, false, 60) == 100);  // no vsync: past the screen
    CHECK(effect_costs::keepTarget(60, 60, true, 144) == 60);
    CHECK(effect_costs::keepTarget(100, 50, false, 60) == 50);    // the frame limit
    CHECK(effect_costs::keepTarget(100, 0, true, 0) == 100);      // no limit, the screen not known
    CHECK(effect_costs::keepTarget(0, 60, true, 60) == 0);        // off
    CHECK(effect_costs::keepTarget(-5, 60, true, 60) == 0);
}

// 3.0.23-beta.2 (the owner: «сделай настройку чтобы не выключали эффекты, пускай фпс просаживается но графика будет»):
// [frames] keep_effects - no target to hold: keep_fps, the light skills and the card's judge all stand still
TEST(effect_costs_keep_effects_holds_no_target) {
    CHECK_EQ(uagfx::effect_costs::keepTarget(60, 0, false, 60), 60);
    CHECK_EQ(uagfx::effect_costs::keepTarget(60, 0, false, 60, true), 0);
    CHECK_EQ(uagfx::effect_costs::keepTarget(0, 0, false, 60, false), 0);
}

// 3.0.24-beta.38 (the owner: «оба»; the laptop's run: 4x MSAA 3-5 ms of a Radeon 610M's 16-21 ms frame): keep_fps's
// first steps - MSAA a step lower each time it is too slow (8, 4, 2, off), the effects only after; a value the player
// picks by hand meanwhile is theirs
TEST(effect_costs_keep_fps_lowers_msaa_first) {
    effect_costs::MsaaCap cap;
    CHECK_EQ(effect_costs::msaaDrawn(4, cap), 4);
    CHECK(effect_costs::lowerMsaa(4, 4, cap));
    CHECK(cap.from == 4 && cap.to == 2);
    CHECK_EQ(effect_costs::msaaDrawn(4, cap), 2);
    CHECK(effect_costs::lowerMsaa(4, 2, cap));
    CHECK_EQ(effect_costs::msaaDrawn(4, cap), 0);
    CHECK(!effect_costs::lowerMsaa(4, 1, cap));  // none left: the effects' turn
    // Direct3D 11, an upscaler, the super-light mode: nothing drawn with MSAA, nothing to lower
    effect_costs::MsaaCap none;
    CHECK(!effect_costs::lowerMsaa(4, 1, none));
    CHECK(!effect_costs::lowerMsaa(0, 1, none));
    CHECK_EQ(none.from, 0);
    // 8x: 4 first
    effect_costs::MsaaCap eight;
    CHECK(effect_costs::lowerMsaa(8, 8, eight));
    CHECK_EQ(effect_costs::msaaDrawn(8, eight), 4);
    // the player sets it by hand meanwhile: theirs, and a new step from it
    CHECK_EQ(effect_costs::msaaDrawn(2, cap), 2);
    CHECK(effect_costs::lowerMsaa(2, 2, cap));
    CHECK(cap.from == 2 && cap.to == 0);
}

// 3.0.24-beta.53 (the owner's «делай все», item 12: the water's timer missed its later batches - the game's water
// drawn in several runs a frame, the first alone timed): the later runs a timed pass of their own whose time goes to
// the water's (timedInto) - keep_fps sees the water's whole cost under one name
TEST(effect_costs_the_waters_later_runs_count_as_the_water) {
    size_t water = 99, more = 99;
    for (size_t i = 0; i < sizeof effect_costs::kTimedPasses / sizeof effect_costs::kTimedPasses[0]; ++i) {
        if (std::string(effect_costs::kTimedPasses[i].key) == "water") water = i;
        if (std::string(effect_costs::kTimedPasses[i].key) == "water_more") more = i;
    }
    CHECK(water != 99 && more != 99);
    CHECK_EQ(effect_costs::timedInto(more), water);
    CHECK_EQ(effect_costs::timedInto(water), water);
    CHECK_EQ(effect_costs::timedInto(0), size_t(0));
}

// 3.0.24-beta.53 (the owner's «делай все», item 13: the dear effects with no timer - the sand, the wet walls): the
// living ground's pass (ground_life_ps: a copy of the picture and a pass over all of it) timed; its switches keep_fps
// may turn off by its cost - the sand, the wet walls, the year, the rain's wet
TEST(effect_costs_the_living_ground_timed_and_its_switches) {
    bool timed = false;
    for (const effect_costs::TimedPass& p : effect_costs::kTimedPasses)
        timed = timed || std::string(p.key) == "ground_life";
    CHECK(timed);
    for (const char* key : {"sand_drift", "wet_walls", "seasons", "rain_wet", "trodden_paths"})  // 3.0.25-beta.3
        CHECK(effect_costs::passOf(key) == "ground_life");
    EffectSettings e = effectsOff();
    e.sandDrift = e.ao = true;
    const effect_costs::Costs c{{"ground_life", 3.4}, {"ao", 0.8}};
    CHECK(effect_costs::pickToDrop(e, c, {}) == "sand_drift");  // the dearer pass first
}

// 3.0.29-beta.34: a slow card with the anime world - the drawing by hand goes first (its cost is in the world's draws,
// no pass tells it), the style itself last: before, its cheap pass was the costliest measured and it went whole
TEST(costs_the_anime_world_loses_its_drawing_by_hand_first_and_goes_last) {
    EffectSettings e = effectsOff();
    e.anime = e.animeDrawn = e.animeHand = e.grass = e.ao = true;
    e.grassThin = false;
    const effect_costs::Costs c = {{"anime", 3.0}, {"ao", 1.0}, {"grass", 2.0}};
    std::set<std::string> gone;
    for (const char* next : {"anime_hand", "grass_thin", "ao", "grass", "anime", ""}) {
        const std::string k = effect_costs::pickToDrop(e, c, gone);
        CHECK_EQ(k, std::string(next));
        if (k.empty()) break;
        effect_costs::drop(e, k);
        gone.insert(k);
    }
    CHECK(!e.animeHand && !e.anime);
    e = effectsOff();  // the usual look: its box is on by default, nothing to turn off
    e.animeHand = e.ao = true;
    CHECK(!effect_costs::handFirst(e, {}) && effect_costs::pickToDrop(e, c, {}) == "ao");
    e.anime = e.animeDrawn = true;
    CHECK(effect_costs::pickToDrop(e, c, {"anime_hand"}) == "ao");  // the player's own, kept
    CHECK(settings::findSetting("effects.anime_hand") != nullptr);  // named on the screen
}
