#pragma once
#include <cstdint>
#include <string>

// 3.0.22-beta.11 (the owner 19.11: «я хочу панорамы горизонта в клиенте красивые», «я хочу чтобы ты нарисовал это на
// видеокарте, не генерировал с помощью ИИ готовое»; docs/superpowers/specs/2026-11-19-horizon-panoramas-design.md):
// the 3D view's horizon. At a region's entry procedural land - this region's climate - is ray-marched into a 360° strip
// (colour and coverage, normal, the sun's shadow and the haze) by the processor in the background
// (win/gpu/horizon_baker); each frame the sky samples the strip and lights it by the night, the sun and the haze. Here:
// the climates (one per core/region_look region) and the strip's geometry.
namespace uagfx::horizon {

enum class Land : uint8_t { Hills, Alps, Desert, Sea, Karst, Canyon, Waste };
struct Rgb {
    float r = 0, g = 0, b = 0;
};
// The land past the map: distances in world units from the map's middle, heights in units up, haze per unit
struct Climate {
    Land land = Land::Hills;
    uint32_t seed = 1;
    float hillAmp = 170.0f, hillFreq = 1.0f / 1400.0f;     // the near hills
    float mountAmp = 4600.0f, mountFreq = 1.0f / 7600.0f;  // the far mountains (mesas, islands, pillars by the land)
    float mountStart = 3000.0f, mountFull = 9000.0f;       // where they begin to rise and stand whole
    float snowLine = 1500.0f, treeLine = 1300.0f;
    float haze = 2.6e-5f;  // the air's thickness: 1 - exp(-distance x haze) of the haze's colour
    // 3.0.24-beta.156: Land::Sea's islands - where its island mask's land begins (0..1; the higher, the fewer)
    float islands = 0.56f;
    Rgb grass, forest, rock, snow, sand;
};
// region_look's names ("Prontera", "Glast Heim"...); "" or unknown -> the default (Prontera's)
Climate climateOf(const std::string& region);
// 3.0.22-beta.17 (R-AN347W, jawaii: snowy Alps behind a tropical island): the region whose climate `map` takes - its
// own (region_look's) or, with none, another's where its land is like it (jawaii the sea's, Comodo's).
// 3.0.24-beta.156 (R-GHNBP2, malangdo of none: Prontera's green hills past the ocean): `seaRound` - its outline
// mostly under its water (kOceanRim of it, ground_heights::rimUnderWater) - "Ocean", the open sea with a few islands
// far off, unless its own climate is a sea's already (Alberta's, Comodo's; jawaii's Comodo)
constexpr float kOceanRim = 0.5f;
std::string climateRegion(const std::string& map, const std::string& lookRegion, bool seaRound = false);

// The strip: the full circle wide, «rise» (the sine of the elevation, as the sky's skyAlong uses it) from kRiseHigh at
// the top row to kRiseLow, kRowsOver of the rows down. 3.0.27-beta.59 (ve_fild05's south east, ve_fild06's south west:
// the land drawn in 3D ends up to 460 lower than the ground under the eye, 60 pixels under the strip's last row - which
// the sky goes on with straight down: the far sea cut off from the land by upright edges): from there on to kRiseEnd at
// the bottom, in taller rows - as low as that end is seen from anywhere on the 180 maps (-0.155)
constexpr float kRiseHigh = 0.35f, kRiseLow = -0.05f, kRiseEnd = -0.16f;
constexpr float kRowsOver = 6.0f / 7.0f;
struct Level {
    int width = 0, height = 0;  // the strip's texels
    int steps = 0;              // the ray's steps at most
    int shadowSteps = 0;        // toward the sun (0: no shadows)
};
// card: effect_groups::cardLevel - 1 (Direct3D 11 or under 4 GB) the weak level, 2 (4 GB) 4096 wide, 3 (8 GB) 8192
// (3.0.22-beta.13, R-VDN9YH: 4096 a texel some 5 pixels wide on a 4K screen); a few rows a frame
Level levelForCard(int card);
float uOf(float x, float z);  // [0,1): atan2(z, x) / 2pi wrapped - u 0 at the world's +x, 0.25 at +z
float riseOfRow(float v);     // v 0 the top row .. 1 the bottom -> rise
float rowOfRise(float rise);
// 3.0.27-beta.58: the share of the sky in the painted sea by how steep one looks down on it (`down`: the sine of the
// look's way under the level) - 3.0.27-beta.59: the drawn one's own (shaders.cpp water()) by [effects]
// water_reflections (0-1): a mirror the more the flatter the look, whole at the level
float seaMirror(float down, float reflections);

// The 3D view looks at a horizon: the switch, the wide view on, the map outdoors and not hung in the sky
bool wanted(bool on, bool wideView, bool outdoors, bool hung);

constexpr float kEyeHeight = 40.0f;  // the bake's eye over the map's ground
// 3.0.24-beta.156 (R-GHNBP2, malangdo: «горизонт чтото не такой как надо»): the climate strip's ray steps at most (a
// map off the world sheet) - the weak level's 64 ran out on the rays between the near land and the far peaks: the
// peaks floated over a band of sky, the land along the horizon a flat wall where the steps ran out
constexpr int kClimateSteps = 1024;

}  // namespace uagfx::horizon
