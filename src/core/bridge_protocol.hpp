#pragma once
#include <atomic>
#include <cstdint>

namespace uagfx::bridge {

// Part 3: the 32-bit driver hands every renderer call to uaro-render64.exe, which draws with Direct3D 12 in a 64-bit
// process (DLSS and frame generation exist only for 64-bit programs). They share one block of memory: BlockHeader,
// the ring from the driver to the renderer, then the ring back (core/bridge_ring.hpp).
constexpr uint32_t kMagic = 0x52423455;  // "U4BR"
constexpr uint32_t kVersion = 66;  // 2: uploads carry the sprite cache's cells (0.13); 3: icons (0.14); 4: what
                                  // sprite a cell's frame is of (0.16); 5: effects (0.18); 6: the water (0.19);
                                  // 7: soft shadows, the glow's light (0.20); 8: colours (0.21); 9: depth of
                                  // field (0.22); 10: smooth map light (0.22.6); 11: torches (0.23); 12: the
                                  // torches' own textures (0.23.1); 13: their flame's brightness (0.23.2); 14:
                                  // the chimneys' smoke (0.24); 15: the lamps (0.25); 16: the fire of skills
                                  // (0.26); 17: the game's effect a draw is of, the fireflies (0.28); 18: the
                                  // maps' hidden lights (0.29); 19: the forest's beams of light (0.30); 20:
                                  // lava (0.31); 21: the characters' shadows (0.32); 22: clouds (0.33); 23: haze
                                  // and fog (0.34); 24: heat haze (0.35); 25: the skills' colours (0.36); 26:
                                  // the portals (0.38); 27: weather (0.39); 28: the start's progress (0.40);
                                  // 29: the timing's count of safe shaders (2.2.2) - and from now on a new number
                                  // at every change of a message (2.2.1 changed two without one); 30: the world's
                                  // scale (2.5.16), uploads in the textures' full colours (2.5.18); 31: the light
                                  // modes (2.5.20); 32: a dyed frame's own colours with its cell (2.5.23); 33: the
                                  // frames shown with frame generation, for the frame counter (2.5.24); 34:
                                  // whether Reflex holds the renderer's frames (2.5.26); 35: the picture the
                                  // renderer last drew its own ground in place of the game's in (3.0.19-beta.42);
                                  // 36: the game's model nodes (GameModel, 3.0.20-beta.3); 37: a frame's nodes
                                  // drawn by the renderer (GameModelsFrame), gameModelsAt (3.0.20-beta.4); 40:
                                  // [effects] own_ground_card (3.0.20-beta.23); 41: [effects] leaves_card
                                  // (3.0.20-beta.34); 42: [view3d] stars, moon, dawn (3.0.20-beta.49);
                                  // 43: [view3d] shadows (3.0.20-beta.50); 44: [view3d] dense_crowns (.51);
                                  // 45: [view3d] ceiling (3.0.20-beta.52); 46: [view3d] vault_rock (.54);
                                  // 47: [view3d] close_gaps (3.0.20-beta.56); 48: [view3d] one_room (.57)
                                  // 49: a draw's sharp copy of a skill's painted picture (3.0.20-beta.68)
                                  // 50: [view3d] near_fade (3.0.20-beta.70); 51: [view3d] room_walls (.71)
                                  // 52: [view3d] ranges (3.0.20-beta.72); 53: [view3d] crown_volume (.73)
                                  // 54: a draw of a sprite the game keeps over everything (3.0.20-beta.78)
                                  // 55: [view3d] crown_light (3.0.20-beta.79); 56: the Camera message carries the
                                  // game's ground factors (3.0.20-beta.80); 57: the block tells where the
                                  // renderer's thread stands (3.0.20-beta.83); 58: the horizon panorama's switch
                                  // (3.0.22-beta.11); 59: the sandstorm's (3.0.22-beta.23);
                                  // 60: the season's fade (3.0.22-beta.24); 61: [view3d] cave_rift,
                                  // cave_crystals, cave_grotto (3.0.24-beta.11); 62: the glass windows'
                                  // effect gone (Wings one lower, 3.0.24-beta.19); 63: [view3d] crown_light
                                  // gone (3.0.26-beta.31); 64: the Camera message carries where the character
                                  // stands (3.0.27-beta.45); 65: the map the player walks to (NextMap,
                                  // 3.0.27-beta.69)

struct alignas(16) BlockHeader {
    uint32_t magic;
    uint32_t version;
    uint32_t toHost;    // bytes of the driver -> renderer ring, from the end of this header
    uint32_t toClient;  // bytes of the renderer -> driver ring, after it
    std::atomic<uint32_t> presented;  // pictures the renderer has shown
    // 3.0.19-beta.42: the picture (its count in presented) the renderer last drew its own ground in place of the
    // game's in, 0 none - the driver then lets the game work out its far ground cells less often (core/ground_thin)
    std::atomic<uint32_t> ownGroundAt;
    // 3.0.20-beta.4: likewise the picture it last drew the game's still models in (core/game_models) - the driver then
    // leaves them out of the game's draw ([view3d] own_models)
    std::atomic<uint32_t> gameModelsAt;
    // 3.0.20-beta.83 (R-EGT98G, core/render_place.hpp): where the renderer's thread stands - the message it takes
    // (0 none), the step in it, since when (GetTickCount), the messages before it (the newest first) - read by the
    // driver once the renderer's process is gone
    std::atomic<uint32_t> placeMessage, placeStep, placeSince;
    std::atomic<uint32_t> placeDone[4];
    uint32_t reserved[2];
};
static_assert(sizeof(BlockHeader) == 64, "the same layout in both processes");

// Texture ids the driver gives out itself, so creating one never waits for the renderer; the renderer's own ids
// (its white texture) stay below.
constexpr uint32_t kFirstClientTexture = 0x40000000;

enum class Msg : uint32_t {
    // driver -> renderer
    SetUiSharp = 1,     // u8 sharp
    PreparePipelines,   // str file
    SetTarget,          // i32 width, height -> TargetSet
    SetScale,           // f64 k, i32 width, height, samples, u8 upscale -> ScaleSet
    SetDrawQuality,     // i32 anisotropy, u8 alpha to coverage, u8 the AI pictures' kinds shown (2.2.1: bits), u8
                        // the sprites' kinds shown (2.2.2: bits)
    CreateTexture,      // u32 id, i32 width, height, levels
    ReleaseTexture,     // u32 id
    Execute,            // a frame record (writeRecord)
    ReadTarget,         // -> TargetPixels
    Present,            // u64 window, i32 output width, height, rect source, u8 vsync, u8 tearing, i32 fps limit,
                        // f32 sharpen, u8 the window in front
    SetSurface,         // u64 a DirectComposition surface handle, valid in the renderer's process
    Camera,             // u8 valid, 12 f32: the game's view matrix of the frame being drawn (DLSS), f32 (1.4.2) the
                        // depth of the point it looks at, f32 the field of view, f32 the sight (3.0.19-beta.6, .24),
                        // 3 f32 the ground's factors (3.0.20-beta.80), u8 known, 2 f32 the 3D grass's middle
                        // (3.0.24-beta.127), u8 known, 3 f32 where the character stands (3.0.27-beta.45)
    Quit,
    Map,                // str: the map the game shows, "" none (AI textures note the textures seen on it)
    IconWanted,         // u64 key, i32 width, height, then width * height ARGB: an icon of a window for the network
    SetEffects,         // u8 glow, i32 glow strength, size, light, u8 shadows, i32 their strength, size, u8 water,
                        // i32 waves, reflections, clarity, u8 colours, i32 saturation, contrast, brightness,
                        // warmth, vignette, u8 depth of field, i32 its strength, range, u8 smooth map light,
                        // u8 torches, i32 their glow, light, flicker, u8 the new flame, i32 its brightness, u8
                        // the chimneys' smoke, i32 its density, u8 the lamps, i32 their light, u8 the fire of
                        // skills' light, i32 its strength ([effects], 0.18-0.26)
    ObjectTexture,      // u32 id, u8 kind (objects::Kind): a texture that is a frame of a map object (0.23.1)
    SetStudio,          // 2.3: uaRO Studio's keys (writeStudioKeys): the X-ray, a pick, A/B
    SetWorldScale,      // 2.5.16: f64 the world's share of the picture (Direct3D 11's [quality] world_scale)
    SetLight,           // 2.5.20: u8 the light modes' flags (core/light_mode.hpp light::Flag; Direct3D 11's own)
    SetProfile,         // 3.0.5-beta.2: u8 [debug] profile - the frame's spans into the log (core/frame_profile.hpp)
    ProfileCut,         // 3.0.5-beta.6: str tag, u8 by cuts - the graphics test's window ends (frame_profile::Flush)
    SeeThrough,         // 3.0.13-beta.26: 8 f32, the hole round the character (core/model_fade.hpp holeOf); .30 u8
                        // flags: 1 fade_models, 2 silhouette
    GameModel,          // 3.0.20-beta.3: a static model node of the game's as it draws it (core/game_models write)
    GameModelsFrame,    // 3.0.20-beta.4: the frame's nodes drawn by the renderer, the colour factors (game_models Frame)
    MapWarps,           // 3.0.25-beta.3: str map, u32 count, count x (i32 x, y) - its warps' cells (writeMapWarps)
    NextMap,            // 3.0.27-beta.69: str: the map the player walks to, "" none (core/next_map)
    SetFiner,           // 3.0.28-beta.3: u8 DLSS draws the world at the picture's own size (core/finer)
    // renderer -> driver
    Hello = 100,        // u8 ok, str adapter (ok) or what failed; u8 DLSS ready (when ok)
    Log,                // u8 level, str text
    TargetSet,          // u8 ok
    ScaleSet,           // u8 ok, i32 samples
    TargetPixels,       // u8 ok, i32 width, height, then width * height ARGB values
    NeedSurface,        // the game's window took no swap chain from this process: a composition surface instead
    Lost,               // str why: the renderer cannot draw any more
    UpscalerReady,      // DLSS came up after the Hello (it starts in the background)
    IconDone,           // u64 key, i32 width, height, then width * height ARGB: that icon made larger
    StartProgress,      // u8 stage, i32 shaders done, i32 of them (core/start_screen.hpp): what its start does
    Timing,             // 2.2.1: the card's work a frame, the last half second (core/gpu_timing.hpp writeTiming)
    LeftOutModels,      // 3.0.24-beta.159: str map, u32 count, count x 9 f32 - Renderer::LeftOutSink's (none: no map)
    GameModelsUnknown,  // 3.0.25-beta.29: u32 count, count x u32 - the frame's nodes it has none of (writeUnknown)
};

}  // namespace uagfx::bridge
