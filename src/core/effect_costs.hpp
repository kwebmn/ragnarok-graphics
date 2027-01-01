#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

#include "core/config_choices.hpp"

namespace uagfx::effect_costs {

// 0.76: what the effects cost the graphics card. The Direct3D 12 renderer times its passes (the log's "GPU: effects a
// frame" line); the driver writes the last half minute's into uaro-graphics\effect-costs.txt, the settings app shows
// them on the Effects page, and [frames] keep_fps turns the costliest off when the game is too slow.
using Costs = std::map<std::string, double>;  // a pass's name -> ms a frame

// 2.2.2: the passes the Direct3D 12 renderer times on its own, in its order (win/gpu/impl.hpp EffectTimer): the key
// Costs and the switches know them by, and the log's words. One table: four lists of them were kept by hand.
struct TimedPass {
    const char* key;
    const char* words;
};
inline constexpr TimedPass kTimedPasses[] = {
    {"ao", "soft shadows"}, {"actor_shadows", "characters' shadows"},
    {"lights", "lights and torches"}, {"mist", "mists"}, {"heat", "heat haze"}, {"grade", "colour"},
    {"weather", "weather"}, {"glow", "glow"}, {"water", "water's copies"},
    {"shafts", "light in the air"}, {"floor", "floor reflections"}, {"bloom", "bloom"},
    {"grass", "grass"},
    // 3.0.5-beta.8 (R-XCHNKD): Direct3D 12's footprints timed too - till then the profile counted them into the pass
    // before them (the interface on «Низькі», the grass on «Середні»; 4 ms on a Radeon 610M); Direct3D 11's key
    {"steps", "footprints"},
    // 3.0.24-beta.53 (item 12: the game's water drawn in several runs a frame, the first alone timed): the later runs,
    // their time the water's (timedInto) - never a cost of their own
    {"water_more", "water's later draws"},
    // 3.0.24-beta.53 (item 13: the dear effects with no timer): the living ground (ground_life_ps - a copy of the
    // picture and a pass over all of it): the sand, the wet walls, the year, the rain's wet
    {"ground_life", "living ground"},
    {"anime", "drawn world"},  // 3.0.29-beta.4
};
// Direct3D 11's own, in its order (win/gpu/renderer11.hpp EffectTime11). 3.0.29-beta.61: one list there too - of its
// three the drawn world was missing from two, and the log told its cost under no name
inline constexpr TimedPass kTimedPasses11[] = {
    {"actor_shadows", "characters' shadows"}, {"lights", "torches' light"}, {"night", "night"}, {"grade", "colour"},
    {"mist", "mists"}, {"weather", "weather"}, {"ao", "soft shadows"}, {"bloom", "bloom"}, {"steps", "footprints"},
    {"heat", "heat haze"}, {"shafts", "light in the air"}, {"glow", "glow"}, {"water", "water's copies"},
    {"floor", "floor reflections"}, {"grass", "grass"}, {"world", "the game's world"},
    {"interface", "the game's interface"}, {"water_more", "water's later draws"}, {"ground_life", "living ground"},
    {"anime", "drawn world"},
};
// 3.0.24-beta.53: the timed pass a pass's time goes to - the water's later runs the water's, the rest their own
size_t timedInto(size_t pass);

// "name ms" a line; parse() skips what does not read.
std::string format(const Costs& c);
Costs parse(const std::string& text);

// The ms the effect behind an [effects] switch costs (its pass's), or below 0 when not measured.
double costOf(const Costs& c, const std::string& key);
// 2.2.1: its timed pass's name, "" when it has none of its own (a group's sum takes each pass once)
std::string passOf(const std::string& key);

// [frames] keep_fps: the switch to turn off next - on, not turned off already: the costliest measured one of a
// millisecond or more; then (2.5.16) what the world's own draws do (the materials, the relief, the characters' light,
// ... - no pass to time); then the costliest measured over 0.05 ms; with nothing measured, the first of a list from
// the usually costliest down. "" when none is left. (2.5.9: Direct3D 11 times its passes too.) 3.0.4-beta.35: the
// grass apart - "grass_thin" first while it is worth a millisecond (or nothing is measured), turned off ("grass") last
// 3.0.5-beta.3: `overMs` - how far the card's work a frame is over keep_fps's (slowForCard's 85 % of a frame at its
// target; below 0 unknown): the grass, thinned, goes first when the others left cost less together than that
// 3.0.29-beta.34: the anime world's drawing by hand before all of it (handFirst), the anime world itself after all
bool handFirst(const EffectSettings& e, const std::set<std::string>& dropped);
std::string pickToDrop(const EffectSettings& e, const Costs& c, const std::set<std::string>& dropped,
                       double overMs = -1.0);
// 3.0.5-beta.3: what the switches keep_fps may still turn off but the grass cost together, measured ones (a pass
// shared by several switches once)
double othersCost(const EffectSettings& e, const Costs& c, const std::set<std::string>& dropped);
void drop(EffectSettings& e, const std::string& key);  // its switch off; "grass_thin": EffectSettings::grassThin
// 3.0.4-beta.11 (R-EQDYNE): the switches keep_fps may turn off that are on in `now` and were off in `was` - turned on
// by hand while the game runs (the console, the settings app): keep_fps leaves them for the rest of the game
std::vector<std::string> turnedOn(const EffectSettings& was, const EffectSettings& now);
// 2.2.2, keep_fps: whether a five-second window was too slow because of the graphics card - under 90 % of the frames
// a second wanted (`target`), and the card's own work a frame (`gpuMs`, below 0 when not measured: the frames alone
// decide) over 85 % of a frame's time at that rate. A game slow for the processor's part (a crowd, a town) keeps its
// effects: turning them off would not help.
bool slowForCard(double fps, int target, double gpuMs);
// 3.0.19-beta.25 (R-GD8UMS: keep_fps 100 with vsync on a 60 Hz screen - never reached, the effects turned off one by
// one while the game ran at the screen's 60): the frame rate keep_fps holds the game to - the least of it, the frame
// limit (0: none) and, with vsync, the screen's refresh (0: not known); 0: keep_fps off
// 3.0.23-beta.2: `keepEffects` ([frames] keep_effects) - no target at all: nothing is turned off for the frames
int keepTarget(int keepFps, int fpsLimit, bool vsync, int refreshHz, bool keepEffects = false);

// 3.0.24-beta.38 (the owner: «оба»; the laptop's run: 4x MSAA 3-5 ms of a Radeon 610M's 16-21 ms frame): keep_fps's
// first steps - MSAA a step lower each time the card holds the game back (8, 4, 2, off), the effects only after. The
// cap holds for the rest of the game while [quality] msaa stays the value it was lowered from: one the player picks by
// hand meanwhile is theirs.
struct MsaaCap {
    int from = 0;  // the setting it was lowered from; 0: no cap
    int to = 0;    // the samples drawn under it (0: none)
};
int msaaDrawn(int setting, const MsaaCap& cap);  // the samples to draw: the setting's, or the cap's
// `drawn`: the samples the renderer draws now (1 or less: none - Direct3D 11, an upscaler, the super-light mode);
// true when MSAA went a step lower (`cap` changed)
bool lowerMsaa(int setting, int drawn, MsaaCap& cap);

}  // namespace uagfx::effect_costs
