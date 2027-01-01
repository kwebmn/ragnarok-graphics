#pragma once
#include <cstdint>

#include "core/config_choices.hpp"

namespace uagfx::light {

// 2.5.20: the light modes - over what the file asks while they last, given back when they end, in a running game:
// - super-light ([quality] super_light) for the weakest graphics cards: no effect and no AI picture, the world at half
//   the picture's size (Direct3D 11; 3.0.27-beta.72: with Direct3D 12 the ground and the houses, the characters at the
//   picture's own - core/small_world), no anisotropy, sharpening, MSAA, TAA, supersampling or (3.0.28-beta.32) DLSS,
//   the world's textures as their colour alone (those with mip levels: the game's mipmaps on),
//   mip levels without blending (Direct3D 12 since 3.0.28-beta.32), and
//   Direct3D 11's own - a 16-bit world target and depth
//   (docs/research/super-light.md);
// - the battery's ([frames] battery_saver) while a laptop runs on its battery: battery_fps frames at most, the effects
//   at most the weak set's, the world at 75 % at most (Direct3D 11), the frame pacer sleeping through, 5 frames when
//   the game is minimised (docs/research/battery.md).
// - 3.0.3-beta.3, another game window's ([windows] others_light) while another game window is the main one (the
//   user, several game windows: the ones not played in light): no effect, AI picture, DLSS, sharpening or
//   supersampling, half the render scale, 10 frames a second - whole again once it is the main one.
// Renderer::setLight; 3.0.28-beta.32: Direct3D 12 takes kFlatWorld and kPointMips.
// kPlainUpscale (2.5.22): the smaller world made larger by one bilinear tap,
// not its own sharpening (Catmull-Rom and CAS, 45 taps a pixel of the picture)
enum Flag : uint8_t { kFlatWorld = 1, kWorld16 = 2, kPointMips = 4, kPlainUpscale = 8 };

struct Overrides {
    bool superLight = false, battery = false;  // the modes on now
    bool other = false;                        // 3.0.3-beta.3: another game window is the main one
    int effectsLevel = 3;                      // the effects' sets at most: 0 none, 1 the weak set's; 3 as the file
    bool aiHidden = false;
    int worldScaleMax = 100, renderScaleMax = 200;  // %
    int fpsMax = 0;                                 // 0: as the file has it
    int minimisedFps = 15;                          // [frames] save_power's in the background
    bool noSharpen = false, noAnisotropy = false, noSupersampling = false;  // the last: MSAA, TAA, ui_native's
    bool pacerSleeps = false;
    bool noUpscaler = false;  // 3.0.3-beta.3: no DLSS
    bool noNearMaps = false;  // 3.0.27-beta.95: super-light without [view3d] near_maps_light
    uint8_t flags = 0;  // Flag
    bool operator==(const Overrides& o) const;
    bool operator!=(const Overrides& o) const { return !(*this == o); }
};
// 3.0.3-beta.3: a game window while another one is the main; 3.0.3-beta.9 (the user: «нагрузку фоновых окон надо
// уменьшить»): one seen - 5 frames a second, one wholly behind another game window - 2 (minimised, either: 2)
enum class Role : uint8_t { Main, Other, Hidden };
Overrides overridesOf(const Config& c, bool onBattery, Role role = Role::Main);
// The AI pictures the game starts with: none in super-light - it shows none of them (aiHidden), so none is opened, read
// or made either (2.5.20 with Direct3D 11; 3.0.27-beta.72 with Direct3D 12 too); back with the next start without it
AiSettings aiAtStart(const Config& c);
// The effects the light modes leave of the effective ones (effect_groups::effective of the file).
EffectSettings effectsOf(const EffectSettings& effective, const Overrides& o);
// [frames] fps_limit (0: none) under them.
int fpsLimit(int file, const Overrides& o);
// 0.85, [frames] save_power: the frames a second the picture is held to - 15 behind another window or minimised; with
// no map (the login, the character select) 60 (3.0.11-beta.188, R-U5A9G4: 30 before - the new login screen's hover
// and its shelf's glide stuttered at 33 ms a frame); 0 in the world (none)
// 3.0.24-beta.42 (the owner: «в случае с мсп надо бы такое ограничение снимать»): `driven` - the game driven over the
// MCP (drivenOverMcp): behind another window as in front
int savePowerFps(bool foreground, bool mapShown, bool driven = false);
// 3.0.26-beta.21 (the owner 14.12 «делаем»): the frames a second of a minimised game - the battery's 5, another game
// window's 2; else with save_power 10 (were some 36 on the mains, 15 ms apart); 0 - none, the loop's own 15 ms nap:
// save_power off, or the game driven over the MCP (as savePowerFps)
int minimisedFps(bool savePower, bool driven, const Overrides& o);
// 3.0.27-beta.69: how long a minimised game's picture is held for them, ms - none while a map loads (its start shows
// some 101 pictures: ten seconds of a map read in 0.3 s)
int minimisedWaitMs(int fps, bool loading);
// An MCP call within kDrivenMs and [mcp] enabled: the game is being driven from afar - it draws, keeps its frames and
// judges its card behind another window as in front
constexpr uint64_t kDrivenMs = 300000;
bool drivenOverMcp(bool mcpEnabled, uint64_t lastCallMs, uint64_t nowMs);
// kFlatWorld: the mip level a world texture is drawn from - its last (its colour alone), or for one with transparent
// texels the last of 16 texels a side or more (leaves and grilles keep their shape); 0: none (no mip levels).
int flatLevel(int width, int height, int levels, bool transparent);

}  // namespace uagfx::light
