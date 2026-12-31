#pragma once
#include <array>
#include <memory>
#include <string>

#include "core/ai/groups.hpp"
#include "core/closed_windows.hpp"
#include "core/key_binds.hpp"
#include "core/login_view.hpp"
#include "core/roext.hpp"
#include "core/ui_theme.hpp"

namespace uagfx {

enum class LogLevel { Error = 0, Info = 1, Debug = 2 };
// [renderer] api (0.46): Direct3D 12, Direct3D 11 (graphics cards without Direct3D 12), or 12 and else 11.
// 2.12: System - uaRO Graphics switched off: the game draws with the system's DirectDraw (its own look)
enum class Api { D3d12, D3d11, Auto, System };
// [display] mode. Auto follows the game: a windowed game keeps its window (ROExt sizes it), full screen becomes
// borderless. Window and Borderless override what the game asks for.
enum class DisplayMode { Auto, Window, Borderless };
enum class UiFilter { Sharp, Smooth };  // [display] ui_filter: how magnified interface pictures are sampled
// 3.0.3-beta.6: [windows] switch_keys - Ctrl+Tab and Ctrl+Alt+1-8 (all), Ctrl+Tab alone (back) or none (off)
enum class WindowKeys : uint8_t { All, Back, Off };
enum class PanelLayout : uint8_t { Row, Column, Icons };  // 3.0.3-beta.8: [panel] layout; 3.0.3-beta.11 icons
// 3.0.11-beta.33: [interface] minimap_way - the way followed on the ground: footprints (steps), a strip (line), none
enum class WayOnGround : uint8_t { Steps, Line, Off };
// 3.0.11-beta.120: [interface] minimap_style - the maps' picture: the game's own (picture) or drawn from the walkable
// cells (scheme)
enum class MapStyle : uint8_t { Picture, Scheme };
// 3.0.26-beta.5 (the chat's way B, stage 4): the chat's look - the original's strip, or the card
enum class ChatLook : uint8_t { Classic, Modern };
// 3.0.11-beta.87 (the concept «Контроллер в интерфейсе uaRO», stage 3): the target's ring on the ground - off, while
// played with the controller, or always (the mouse's fight too)
enum class TargetRing : uint8_t { Off, Pad, Always };
// 3.0.11-beta.95: [interface] mob_hp - the monsters' HP bars: none, the target's, the target's and the wounded's, all
enum class MobHp : uint8_t { Off, Target, Wounded, All };
// 3.0.25-beta.24 (RO Classic+ 6 of the owner's pick 10.12): [interface] party_buffs - the party panel's buffs: all as
// the server tells them (as before), only the character's own with their seconds left, or none
enum class PartyBuffs : uint8_t { All, Mine, Off };
// 3.0.25-beta.25 (RO Classic+ 8 of the owner's pick 10.12): [display] number_style - the damage digits as the game
// draws them, with a dark edge round them, or that edge and gold, red and green by whose number (core/number_styles)
enum class NumberStyle : uint8_t { Game, Bold, Gold };
// 3.0.27-beta.12 (RO Classic+ idea 15): [interface] number_motion - the damage numbers' way (core/damage_numbers.hpp)
enum class NumberMotion : uint8_t { Game, Up, Side, Scatter };
// 3.0.24-beta.116 (the 3D combat concept, the owner: «уголки или кольцо… выбор в настройках»): [view3d] crosshair
enum class CrosshairStyle : uint8_t { Corners, Ring };
// 3.0.11-beta.88 (stage 4): how the controller's left stick walks - holding the game's cursor out (as before), or the
// pad asking for the cell itself with an arrow on the ground
enum class PadWalk : uint8_t { Mouse, Arrow };
// 3.0.11-beta.103 (the owner: «можешь сделать настройку, чтобы можно было выбрать эту стрелку в конфигураторе»):
// [interface] walk_arrow - the look of the stick's arrow on the ground, the variants of the doc «Стрелка хода с
// контроллера - варианты»: chevrons (its advice, B), a slim tapered arrow (A), beta.102's arrow of the concept, a ring
// round the feet with a pointer (C), dots of the way (D), the cell alone (E), none
enum class WalkLook : uint8_t { Off, Chevrons, Slim, Concept, Ring, Dots, Cell };
// 3.0.11-beta.198 (the tester: «курсор миші стандартний не дуже підходить в загальний стиль»; the owner: «да, сделай
// возможность курсор менять»): [interface] cursor - the game's own cursor, or the interface's: dark glass in a gold
// edge, or white in a dark one (core/cursor_art)
enum class CursorLook : uint8_t { Game, Dark, Light };
// 3.0.11-beta.35: [interface] buffs - the character's buffs: the game's own icons (off), the driver's column under the
// minimap, a row under it
enum class BuffsLook : uint8_t { Off, Column, Row };
// 3.0.11-beta.63: [interface] buffs_overflow - what the buffs' column does not hold: under «ще N» (more), in a second
// column on its left - the row's in a second row (column)
enum class BuffsOverflow : uint8_t { More, Column };
// 3.0.11-beta.36: [interface] character - the game's own Basic Info window (off), the character block with bars, with
// rings
enum class CharacterLook : uint8_t { Off, Bars, Rings };
// [display] window_art (0.41): how crisp text enlarges the windows' buttons, frames and labels - xBR (core/xbr.hpp),
// the AI (with [ai] ui_pieces) or as the game's pixels.
enum class WindowArt { Xbr, Ai, Pixels };
// 3.0.22-beta.6 (idea 10, core/dpi_aware): the game's window per-monitor DPI aware - where Windows' scaling leaves it
// short of the monitor in full screen (auto), always, never
enum class DpiAware : uint8_t { Off, On, Auto };

// [ai] (0.12; 0.11's [quality] ai_textures, ai_budget and ai_denoise are read when [ai] has no such key): the world's
// textures enlarged by a neural network (Real-ESRGAN): 0.48 - the pictures of the texture pack uaro-textures.zip next
// to uaRO.exe (upscaled.grf until 0.47), its builder on the Texture pack page.
struct AiSettings {
    // 1.5.8: the texture pack's pictures shown; generate (below) is a switch of its own, either one turns the AI
    // textures on.
    bool enabled = false;
    bool on() const { return enabled || generate; }
    // What it works on, the kinds the driver tells apart by how the game draws them (core/ai/kinds.hpp).
    bool ground = true;
    bool objects = true;   // buildings, trees, water
    // The sprites (pixel art the network may change too much), told apart by their files' folders (0.16; 0.13-0.15's
    // one "sprites" key sets all four where none of them is in the file).
    bool monsters = false;  // and homunculi, mercenaries
    bool players = false;   // bodies, heads, headgear, weapons, shields
    bool npcs = false;
    bool items = false;     // on the ground
    bool sprites() const { return monsters || players || npcs || items; }
    // 2.5.23: a sprite frame the game draws in a dye (the clothes' or the hair's colours) - the pack's picture of the
    // frame in its own colours, coloured as the dye (core/ai/recolour.hpp)
    bool dyes = true;
    bool effects = false;  // light and sparks
    bool icons = true;     // 0.14: item and skill icons in the game's windows (crisp text's twins)
    bool uiPieces = true;  // 0.15: with icons, the windows' small pieces too - buttons, tabs, slots (baked-in text)
    std::string model = "general";      // ground and objects: general (realistic) or anime (drawn)
    std::string spriteModel = "anime";  // sprites and effects
    // 1.6: a model for each group of pictures ([ai] model_<group>); "" - its family's. 2.5.28: 38 groups, the eight
    // of before their families ([ai] model_world, model_players ...; model_monsters and model_npcs are their head
    // group's own), and a family of none as model (the world) or sprite_model (the rest) say.
    std::array<std::string, ai::kGroups> models{};
    std::array<std::string, ai::kFamilies> familyModels{};
    const std::string& modelFor(ai::Group g) const {
        const std::string& own = models[size_t(g)];
        if (!own.empty()) return own;
        const ai::Family f = ai::familyOf(g);
        ai::Group head = g;
        if (ai::headOf(f, head) && !models[size_t(head)].empty()) return models[size_t(head)];
        const std::string& family = familyModels[size_t(f)];
        if (!family.empty()) return family;
        return f == ai::Family::World ? model : spriteModel;
    }
    // 1.6.3: pictures smaller than small_side a side (both sides, the game's pixels) by small_model whatever their
    // group's - anime 6B redraws a 24x24 icon its own way.
    bool smallPictures = false;
    int smallSide = 48;  // 16-256
    std::string smallModel = "anime";
    const std::string& modelForPicture(ai::Group g, int width, int height) const {
        return smallPictures && width < smallSide && height < smallSide ? smallModel : modelFor(g);
    }
    int denoise = 25;  // % of the grain the general model smooths away (Real-ESRGAN's denoise strength)
    int scale = 4;     // the result 4 or 2 times the game's texture (2: a quarter of the video memory)
    int budget = 2;    // ms of GPU time a frame, 1-20
    int minSize = 16;  // the textures it takes: both sides from min_size to max_size, 16-1024 (0.17: 16, was 64)
    int maxSize = 512;
    // 0.42: the network makes in the game what the texture pack (uaro-textures.zip) does not have (0.48: and writes it
    // into the pack) - a debugging aid of the pack's maker. Off: no model is even loaded; the players' textures come
    // from the pack. 1.5.8: with the pack off (enabled 0) it makes every picture anew and keeps none - the models
    // tried without touching the pack.
    bool generate = false;
    bool ahead = true;  // a map's textures the pack's index knows are taken at once, not when they come into view
    // 0.57: Direct3D 11 keeps the pictures compressed in video memory (BC1/BC3): "on", "off", "auto" (a card under
    // 3 GB)
    std::string compress = "auto";
    bool operator==(const AiSettings& o) const;
    bool operator!=(const AiSettings& o) const { return !(*this == o); }
};
// The page's sets: Recommended (the defaults: ground and objects), All (every kind), Custom (anything else).
enum class AiPreset { Recommended, All, Custom };
AiPreset aiPresetOf(const AiSettings& a);  // whatever `enabled` is
AiSettings aiPresetSettings(AiPreset p, bool enabled);  // Custom: the defaults
bool aiKind(const AiSettings& a, int kind);  // ai::Kind order: ground, objects, sprites, effects, icons
// The settings as one word for uaro-render64.exe's command line ("enabled=1;ground=1;...;ahead=1") and back.
std::string aiArgument(const AiSettings& a);
AiSettings parseAiArgument(const std::string& word);

// [effects] (0.18): the picture made more modern by the driver, drawn on top of what the game draws. They apply while
// the game runs; Pause switches them off with the other improvements.
// 2.2: the Effects page's set (core/effect_groups.hpp) - the card's size picks which effects are on, its groups
// (light, water...) each on or off with a strength; custom: every switch as written below.
enum class EffectPreset { Auto, Off, Weak, Medium, Strong, Custom };
// 2.2.1: the picture's fixes a group of their own; 2.6.22: fourteen, by what the eye is on (the user: «непонятно что
// где искать»), the ten before read from an old file (legacyGroups) until written into the effects
constexpr int kEffectGroups = 14;
constexpr int kOldEffectGroups = 10;

// 3.0.18-beta.183: [effects] skill_looks (EffectSettings::skillLooks)
enum SkillLooks : int { kSkillOriginal = 0, kSkillImproved = 1, kSkillRedrawn = 2, kSkillSoft = 3 };

struct EffectSettings {
    EffectPreset preset = EffectPreset::Custom;  // an ini without it keeps its switches
    bool groups[kEffectGroups] = {true, true, true, true, true, true, true, true, true, true, true, true, true, true};
    int groupStrength[kEffectGroups] = {100, 100, 100, 100, 100, 100, 100,
                                        100, 100, 100, 100, 100, 100, 100};  // %, 0-200
    // 2.6.22: an old file's group_<word> of the ten groups before (effect_groups::hasLegacy, settleLegacy)
    bool legacyGroups[kOldEffectGroups] = {true, true, true, true, true, true, true, true, true, true};
    int legacyStrength[kOldEffectGroups] = {100, 100, 100, 100, 100, 100, 100, 100, 100, 100};
    // 0.22.6: the map's baked light - torches' and lamps' pools, the shadows of houses and trees on the ground -
    // smooth instead of blotches and steps (the ground's coarse lightmap blurred within its cells). On by default.
    bool smoothLight = true;
    // (2.7.32's soft_map_light - the map's strong light laid over its ground and walls softly - gone in 2.7.33 at the
    // user's word: by the sewers' torch it changed nothing to be seen.)
    // 0.23: the maps' torches drawn anew (core/torch.hpp) - a flame that burns and sparks instead of the game's
    // magnified drop, a soft glow in the air around it instead of its red blotch, and its warm flickering light on
    // the ground and the walls. On by default.
    bool torch = true;
    bool torchFlame = true;     // 0.23.2: the new flame; else the game's own picture of it (the rest stays new)
    int torchBrightness = 100;  // %, 0-200 (0.23.2): how bright the new flame burns
    int torchGlow = 100;    // %, 0-200: the glow around the flame
    int torchLight = 100;   // %, 0-200: the light it throws around
    int torchFlicker = 50;  // %, 0-100: how much it flickers
    // 3.0.16-beta.16 (the owner: «тени от факелов и ламп» - «начинай»): torch_shadows - the torches' and the map's
    // lamps' light stopped by walls, models and the ground between (core/point_shadows.hpp, Direct3D 12); off at first.
    // torch_shadows_strength %, 0-100: how dark a shadow is (100 none of that light)
    bool torchShadows = false;
    int torchShadowsStrength = 80;
    // 3.0.16-beta.30 (the owner: «делай» - Korangar's light through the leaves): torch_leaf_light - a tree's leaves
    // between a lamp and the ground let a part of its light through, green, in spots (their own atlas rows,
    // torch_shadows.cpp); a part of torch_shadows, off at first
    bool torchLeafLight = false;
    // 3.0.19-beta.32: [view3d] vault - in the 3D view a dungeon's vault (core/cave_vault) over its passages; not of the
    // effects' presets (effectsOff leaves it): the 3D view's own sky
    bool caveVault = true;
    // 3.0.19-beta.33: [view3d] grass - in the 3D view the grass as blades in the world (core/grass3d) where the
    // grass grows ([effects] grass, its amount); not of the presets either
    bool grass3d = true;
    // 3.0.19-beta.40: [view3d] weather - in the 3D view the weather as particles in the world round the eye (core/
    // weather3d), falling in depth; off: the screen's layers as in the game's own view
    bool weather3d = true;
    // 3.0.20-beta.49 (the owner's «делай 1-9», 3 - the 3D view's night sky and dawn): [view3d] stars, moon, dawn - the
    // 3D sky's parts (sky3d_ps's skyAlong, the water's reflection of it): stars and the moon at night, a warm glow
    // along the horizon while the night comes and goes; each its own switch, on at first; not of the presets
    bool skyStars = true, skyMoon = true, skyDawn = true;
    // 3.0.20-beta.50 (the owner's «делай 1-9», 2 - a trial): [view3d] shadows - in the 3D view under the open sky the
    // houses', the trees' and the ground's shadows from the map's own models and ground (core/sun_shadows), the
    // painted ones taken out of the own ground's light meanwhile; Direct3D 12, with the own ground. Off at first
    // (2.1.4 took «Тени от солнца» and «Настоящие тени» out at the owner's word); not of the presets
    bool sunShadows3d = false;
    // 3.0.20-beta.51 (the owner's «делай 1-9», 4): [view3d] dense_crowns - in the 3D view the leaves of the trees
    // drawn from the card ([effects] leaves_card) twice more, turned about the crown's middle (core/foliage
    // crownTurn): fuller crowns from the eyes' level. Off at first; not of the presets
    bool denseCrowns = false;
    // 3.0.20-beta.73 (the owner: «деревья очень примитивные ... в 3д видно все недостатки»): [view3d] crown_volume -
    // a tree's leaf faces drawn again, stood up on the trunk's line (core foliage::crownStood): a body for the crown
    // seen from the side (3.0.20-beta.79: once a face, not twice). Off - on the owner's word
    bool crownVolume = false;
    // 3.0.20-beta.52 (the owner's «делай 1-9», 5): [view3d] ceiling - in the 3D view a flat ceiling at the walls' top
    // in a house or a castle's hall (core/cave_vault buildCeiling); a dark nothing over the walls until now
    bool ceiling3d = true;
    // 3.0.20-beta.54 (the owner's «делай 1-9», 5, part 2): [view3d] vault_rock - a dungeon's vault wears the picture
    // of the map's own rock (core/cave_vault rockPicture) in place of its noise
    bool vaultRock = true;
    // 3.0.24-beta.11 (the owner 26.11 «Небо в разломе», «с вариантами 1 и 2», «включить сразу у всех»; core/cave_look):
    // [view3d] cave_rift, cave_crystals, cave_grotto - Comodo's cave: the rift with the night sky and fireworks,
    // crystals on the vault, the water's light and stalactites
    bool caveRift = true, caveCrystals = true, caveGrotto = true;
    // 3.0.20-beta.56 (R-2BX4BG «скала прозрачная какая-то»): [view3d] close_gaps - the gaps of the models made for
    // the view from above (a cap hung over an open-topped base) closed in the models our renderer draws
    // (core/model_gaps); a node as it is captured - a change shows from the next map
    bool closeGaps = true;
    // 3.0.20-beta.57 (R-J3GKD9 «тут другие комнаты видны»): [view3d] one_room - in a house's map (many rooms side by
    // side, core/rooms) the 3D view draws the room the player stands in alone: the others as if nothing were there
    bool oneRoom3d = true;
    // 3.0.20-beta.70 (the owner's picks of the camera's options, «а и б»): [view3d] camera_walls - the 3D view's
    // camera stops at the drawn models' own triangles (core/camera_solids), not at their boxes; [view3d] near_fade -
    // what stands nearer the eye than view3d::kNearWhole dissolves by a screen pattern down to the near plane, where
    // it was cut as by a knife
    bool cameraWalls3d = true;
    bool nearFade3d = true;
    // 3.0.20-beta.71 (the owner's pick (a) of the interiors' options, «ок, а»): [view3d] room_walls - in a house's
    // map the makers' black blocks beside the rooms given the room's own wall picture in the 3D view
    // (core/room_blocks; where the driver draws the ground itself); 3.0.27-beta.77: a change shows at once
    bool roomWalls3d = true;
    // 3.0.20-beta.72 (the owner: «горизонт ... сделать бы его красивее», «да, нужны подробности»): [view3d] ranges -
    // far ranges along the 3D view's horizon (view3d::Ranges, skyAlong)
    bool skyRanges = true;
    // 3.0.22-beta.11 (the owner 19.11: «я хочу панорамы горизонта в клиенте красивые», «сразу включать»): [view3d]
    // panorama - the region's land drawn by the card all round the 3D view's horizon (core/horizon), the far ranges
    // where it is not
    bool skyPanorama = true;
    // 3.0.24-beta.58 (the owner 28.11: «то что игрок описал, но для каждой карты и местности отдельно», «K = 4, с
    // подьемом»): [view3d] far_landmarks - the panorama's real neighbours (win/gpu/horizon_baker), the far towns and
    // castles raised by distance so they read from afar: 1 as in the maps .. 4 (core realhz::raiseOf's k)
    int farLandmarks = 4;
    // 3.0.24-beta.62 (the owner 29.11: «Вариант 1: соседи в 3D вплотную», «всем»): [view3d] near_maps - past the map's
    // edge the neighbouring maps' real ground, trees and houses in 3D (core/near_ring; Direct3D 12), on for everyone
    bool nearMaps = true;
    // 3.0.27-beta.16 (RO Classic+ idea 21: «соседние карты за краем и в обычном виде»): [view3d] near_maps_normal - the
    // near ring in the game's own view as well, where it shows black past the edge (the renderer's ringView); off
    bool nearMapsNormal = false;
    // 3.0.27-beta.69 (F168; the owner's PC 25.12: a map there in 0.3 s, the world past its edges 3-6 s after it):
    // [view3d] next_map_ahead - the map the player walks to (core/next_map) read before they come there
    // (win/gpu/map_world expect), the 64-bit renderer's; its world there at once with the ring in view
    bool nextMapAhead = true;
    // 3.0.24-beta.74 (the owner 29.11: «сделай просто дерижабли и чтобы их было видно на каждой карте и они двигались
    // в небе»): [view3d] airships - the game's airship crossing the sky of every map outdoors (core/airships;
    // Direct3D 12), on: asked for on every map
    bool airships = true;
    // 3.0.24-beta.131 (the owner 1.12: «в море корабли плавать должны, а в озерах лодки», «делай»): [view3d] sea_ships
    // - the game's ships under way on the open sea round a map, far out past its edge; [view3d] lake_boats - its boats
    // on the map's lakes and rivers, off their shores (core/vessels; Direct3D 12, the 3D view)
    bool seaShips = true;
    bool lakeBoats = true;
    // 3.0.24-beta.78 (the owner 29.11: «есть какаято дымка - ее надо убрать, органичение на просмотр видно что в
    // дали какието полосы появляются» - ideas 4 and 5 «надо делать»): [view3d] world_bend - past the game's sight the
    // own far land bends under the horizon as on a round world (own_ground::bendFor; Direct3D 12): the world's end
    // behind the horizon, no haze needed to hide it; [view3d] haze - the haze over the far land all the same (off:
    // none where the land bends; elsewhere - Direct3D 11, the game's world alone - it hides where the world ends)
    bool worldBend = true;
    bool view3dHaze = false;
    // 3.0.24-beta.79 (the owner 29.11 on gef_fild07: «стыки между картами ... получилось немного некрасиво», idea 1):
    // [view3d] ease_seams - the near ring's neighbours' borders by the seams (the makers' ledges, trenches and ridges
    // no one walks on) eased to the ground across (nearring::softenBorders)
    bool easeSeams = true;
    // 3.0.27-beta.96 (F223): [view3d] edge_land - the 3D view outdoors with «Своя земля» and the neighbours not drawn
    // (the super-light mode): the plain land past the map's edges over the makers' black there
    bool edgeLand = true;
    // 3.0.24-beta.159 (R-SC9HX6 «два Геффена»: from gef_fild07 its painted copy of Geffen stood before the real town
    // the ring draws; the owner: «прятать копию и показывать настоящий Геффен»): [view3d] real_towns - a field's
    // copy of the town beside it in the ring left out (nearring::backdropOf), the game's own of it hidden by the
    // driver while the ring is drawn; off - as before (the town's walls by the seam left out, .72)
    bool realTowns = true;
    // 3.0.27-beta.8 (the owner 16.12 «а»: RO Classic+'s seam table of 266 joins - ours edges touching stood 20-102
    // cells too far, median 50, the painted borders of two maps side by side): [view3d] seams_by_portals - the near
    // ring's neighbours and the next maps placed so that a warp's landing lies on the warp (worldplace::Rule::Landing),
    // their painted borders past the portals under ours, their models there left out; 3.0.27-beta.59: at the heights
    // their portals and their seams ask for (core/seam_lifts); off - their edges touching (3.0.24-beta.63), by the
    // medians of their dry land; the map's world built again at once
    bool seamsByPortals = true;
    // 3.0.24-beta.80 (the owner 29.11: «посмотри на нарисованную карту мира, как должен выглядеть мир», ideas 6 and
    // 2): [view3d] far_maps - past the near ring the next maps' real ground (their hills and valleys, their light,
    // their water) in the made-up land's place; [view3d] world_sea - past a coast the open sea of the world map's
    // painting (worldmap::openSea)
    bool farMaps = true;
    bool worldSea = true;
    // 3.0.24-beta.155 (R-PE6GJP, cmd_fild02: «в дали есть без текстур горы»; the owner's «делать»): [view3d]
    // far_textures - the next maps' land in their own pictures, small (core/far_tiles: a chunk's own), not in one
    // colour a place (3.0.24-beta.92)
    bool farTextures = true;
    // 3.0.24-beta.129 (the owner's «делай 1-5», 1): [view3d] one_sea - in the 3D view the map's water all ours (core
    // terrain::waterFlat: its cells joined into rectangles, flat at the level) from the camera on, the game's quads of
    // it left out - with the neighbours' water and the sea round the map one flat sea: no slit where the game's waves
    // dipped by a flat one (R-K425VA «полосы в воде»), and no draw a cell
    bool oneSea = true;
    // 3.0.24-beta.96 (the desktop check 30.11: light strips by alb2trea's island - which of the 3D world's parts is
    // missing there): [view3d] hide_part, a check on the debug page - one part left out of the 3D view at once: 0 none,
    // 1 the near ring's ground, 2 the land past it (the outskirts), 3 the neighbours' water, 4 our water, 5 the sea's
    // frame, 6 the far models
    int hidePart = 0;
    // 3.0.16-beta.25 (the owner: «давай» - the body's stamp, from nostalRE): body_stamp - after the game's characters'
    // sprites (drawn writing no depth) each one's shape put into the depth a little behind its feet: an effect drawn
    // after them falls behind the body where it lies behind it (a ring's far half), in front where it lies in front
    // (win/gpu/body_stamp.cpp, Direct3D 12); off at first
    bool bodyStamp = false;
    // 3.0.16-beta.29 (the owner: «делай» - the sharp pixels, Korangar's idea): sharp_sprites - the characters', the
    // monsters' and the NPCs' sprites close up drawn as clean squares of their pixels with a soft edge one screen
    // pixel wide (no blur, no flicker); far off as before (shaders.cpp sharpTexel); off at first
    bool sharpSprites = false;
    // 0.24: the chimneys' smoke - each puff the game sends up drawn as billowing smoke, its wisps changing as it rises,
    // instead of the same small picture blown up. On by default.
    bool smoke = true;
    int smokeDensity = 100;  // %, 0-200: how thick it is
    // 0.25: the lamps' light - the lights the maps' makers placed (only baked into the ground until now) falls on the
    // characters and the walls too, and the fire-coloured ones flicker. On by default.
    bool lamps = true;
    int lampsLight = 60;  // %, 0-200: how bright
    // 0.26: the fire of skills - fire walls, bolts, meteors: effects whose pictures are fire-coloured - lights the
    // ground, the walls and the characters around it a little, as a torch does. On by default.
    bool fireLight = true;
    int fireLightStrength = 100;  // %, 0-200
    bool skillColours = true;  // 0.36: the other skills too, each in its own colour (ice blue, lightning white...)
    bool lightOrbs = true;     // 2.7.25: Ruwach's orb a small ball of light at the head of its trail (core/glint.hpp)
    // 0.37: the skills a little softer - their pictures' colour and alpha, as the aura's. On by default.
    bool skillsSoft = true;
    int skillBrightness = 80;  // %, 0-100 of the game's
    // 0.27: the level 99 aura - its ring, bubbles and circle - softer than the game draws it. On by default.
    bool aura = true;
    int auraBrightness = 50;  // %, 0-100 of the game's
    // 3.0.13-beta.15 (the owner's pick 8 of «50 идей»: «Аура не закрывает порталы»): a level 99 aura standing on a
    // warp portal drawn faint (core/aura_portal) - off as new looks are
    bool auraPortals = false;
    // 3.0.13-beta.30 (the owner: «давай попробуем просто силует», pick 6 of «50 идей»): the character's parts hidden
    // behind a house, a tree or a wall drawn over them as a light silhouette - off as new looks are
    bool silhouette = false;
    // 3.0.13-beta.20 (the owner's pick 9 of «50 идей»): others' skill effects - on actors neither the character nor a
    // party member here - at 30 % of the game's (a guild war, the market); off as new looks are
    bool crowdEffects = false;
    // 3.0.15-beta.11 (the owner: all the mages' skills in one go, «удобно переключать»): [effects] mage_effects - the
    // Mage's, Wizard's and Sage's skill effects in their own look (core/mage_looks), off as new looks are; under it
    // each part on its own: the casting (core/cast_look; beta.2's new_casting), the fire, water (beta.8's Storm Gust),
    // wind, earth and ghost skills
    bool mageEffects = false;
    bool mageCasting = true, mageFire = true, mageWater = true, mageWind = true, mageEarth = true, mageSpirit = true;
    // 3.0.16-beta.27 (the owner: Safety Wall's and the portals' look «слишком уж жесткие ... приглушить по типу как мы
    // сделали с фаерволом» - «2», one choice for all): mage_soft - every class's new skills' effects soft: the game's
    // own added light, tinted a little in the element's colours and brighter (Part::Soft), not the crisp layer
    bool mageSoft = false;
    // 3.0.18-beta.181 (the owner: Storm Gust «как в игре, только чётко»): crisp_storm_gust - Storm Gust as the game
    // draws it (its colours, its added light; the mages' look aside for it), its snow drawn again at real resolution
    // (core/sharp_specks, win/sharp_specks); off as new looks are
    bool crispStormGust = false;
    // 3.0.18-beta.183 (the owner: «оригинал, улушеный орининал и перерисованый ... для всех скилов магов», «и других
    // професий», «лучше одним пунктом»): [effects] skill_looks - every class's skills, one choice over what the set and
    // the groups leave on (effect_groups::looksStyled): the game's own, the game's made sharp (Storm Gust's snow so
    // far), redrawn (the classes' new looks), redrawn soft (mage_soft). The player's own, as the clock is.
    int skillLooks = 3;  // SkillLooks - 3.0.18-beta.186: the owner's «redraw soft поставь по умолчанию»
    // 3.0.18-beta.184 (the owner: «сделай все без остановки»): every skill's sheets of specks (the snow, the sparkles)
    // drawn anew at real resolution (core/sharp_specks) - made by looksStyled: any look but the original, while the
    // set and the groups leave the skills' looks on. The driver's own, no file's.
    bool sharpSpecks = false;
    // 3.0.15-beta.12 (the owner: «делай еффекты по всем остальным персонажам»): every other class's skills likewise
    // (core/mage_looks.hpp lookOf), a switch a branch, off as new looks are
    bool swordEffects = false, acolyteEffects = false, archerEffects = false, thiefEffects = false;
    bool merchantEffects = false, otherEffects = false;
    // 3.0.16-beta.1 (the owner: «делай все»): the hits, items, states, travel, monsters likewise
    bool hitEffects = false, itemEffects = false, statusEffects = false, travelEffects = false, monsterEffects = false;
    // 0.28: the maps' fireflies - those the game shows and those the maps' makers placed that it does not - glow,
    // flash now and then and light a little around them. On by default.
    bool fireflies = true;
    int firefliesBrightness = 100;  // %, 0-200
    // 3.0.7-beta.3 (the user: «сделать как лампы, чтобы от них исходил свет и освещал карту дополнительно. а их
    // убрать, разным светом»): with fireflies on, each lights the map from its place as a lamp, its own colour; the
    // fireflies themselves drawn in the air (the game's anew) only with this on, the game's left out with it off. Off
    // by default.
    bool fireflyDots = false;
    // 0.29: the maps' hidden lights - glows, pools of light, the towers' dust the maps' makers placed and the game
    // never shows - drawn from the map's file. On by default.
    bool mapGlows = true;
    int mapGlowsBrightness = 100;  // %, 0-200
    // 3.0.7-beta.1 (the user: «чтобы подсвечивали но не рисовались сами шары»): their orbs drawn in the air; off -
    // the light they throw alone. Off by default.
    bool mapGlowOrbs = false;
    // 0.30: the forest's beams of light (Umbala, Geffenia, Glast Heim) - soft ends, light shimmering as through
    // moving leaves, dust in them, light where they fall. On by default.
    bool rays = true;
    int raysBrightness = 100;  // %, 0-200
    // 0.31: lava (the Magma Dungeon, tak_run) - its crust drifting, its cracks glowing, its heat lighting the walls
    // and the characters around it. On by default.
    bool lava = true;
    int lavaBrightness = 100;  // %, 0-200
    // 0.32: the characters' shadows - each layer of their sprites laid on the ground from their feet, away from the
    // light - instead of the game's round ones. On by default.
    bool actorShadows = true;
    int actorShadowsStrength = 55;  // %, 0-100: how dark
    // 2.6.15: the game's round spot under the characters with their own shadows too; off - no two shadows: only where
    // none of theirs falls (core/actor_shadows.hpp spotShares). Off by default, at the player's word.
    bool actorShadowsSpot = false;
    // 0.35: heat haze - the picture shimmers over the torches' flames, burning skills, lava and far off over the
    // desert. On by default.
    bool heat = true;
    int heatStrength = 100;  // %, 0-200
    // 0.38: the portals glow around (2.7.54: the map warps; the air's swirl gone). On by default.
    bool portals = true;
    int portalsStrength = 100;  // %, 0-200
    // 2.7.48: portals - the game's warp zone drawn anew, sharper. 2.7.53: off while its draws were recorded (git
    // eea888f). 2.7.54: the game's own draws of the map warps shaded anew where it draws them (core/portal.hpp
    // partOf, portal_draw_ps) - on by default
    bool portalNew = true;
    // 0.39: the driver's own weather (core/weather.hpp): snow in Lutie, leaves in Payon, sand about Morroc, rain over
    // Niflheim and Einbroch. On by default.
    bool weather = true;
    int weatherAmount = 100;  // %, 0-200: how much of it
    // The game's light and sparks - what it adds to the picture: skills, portals, lamps - shine with a soft glow
    // (bloom from those draws alone; the rest of the picture keeps its brightness).
    bool glow = false;
    int glowStrength = 100;  // %, 0-200: how bright the glow is
    int glowSize = 50;       // %, 0-100: how far it spreads
    int glowLight = 50;      // %, 0-100 (0.20): how much the light falls on what is around, in its colour
    // 0.20: soft shadows where surfaces meet - at the walls, in the corners of buildings, under trees - on the map
    // and its models (screen-space ambient occlusion); the characters and the effects keep their light.
    bool ao = false;
    int aoStrength = 60;  // %, 0-100: how dark
    int aoSize = 50;      // %, 0-100: how far from a corner
    // 0.19: the maps' water drawn anew - waves, the picture above it reflected, the sun's glints, the bed seen
    // through it and darker with depth, foam along the shore.
    // 0.21: the picture's colours (not the interface's): saturation and brightness 100 as the game, contrast too;
    // warmth 50 neutral, less colder, more warmer; a vignette darkens the corners. 3.0.25-beta.3 (the owner 9.12
    // «бери все», after players on Reddit called a remake's colours «eye-searing»): saturation and contrast start at
    // 100 % as the game - they were 115 and 108 (a file still holding both: app/installer's step grade_as_game).
    bool grade = false;
    // 3.0.29-beta.4 (the owner 30.12: «сделай аниме, с возможностью включить и выключить»): the world as if drawn - its
    // picture in clean patches, light in soft steps, thin outlines (anime_flat_ps, anime_ps); the characters, the
    // monsters, the effects and the interface as they are. By hand only: in no set of the effects.
    bool anime = false;
    int animeLines = 60;        // %, 0-100: how dark the outlines are
    // 3.0.29-beta.8 (the owner: drawn by the card, no picture's file remade): the pictures of the ground, the houses
    // and the trees drawn anew too (gpu/drawn_pictures.cpp); part of anime
    bool animeDrawn = true;
    // 3.0.29-beta.10: its water drawn (water()'s animeWaterBody) and its crowns and grass (anime_ps, meadow_ps)
    bool animeWater = true, animeLeaves = true;
    // 3.0.29-beta.13: the houses' and the ground's lines drawn as by hand (shade()'s handDrawn), the paving laid anew
    bool animeHand = true, animePaving = true;
    int gradeSaturation = 100;  // %, 0-200
    int gradeContrast = 100;    // %, 50-150
    int gradeBrightness = 100;  // %, 50-150
    int gradeWarmth = 50;       // %, 0-100
    int gradeVignette = 25;     // %, 0-100
    // 0.22: depth of field - sharp around the character in the middle of the screen, the rest softer with the
    // distance in depth from it (tilt-shift: the map looks like a model).
    // 0.63: night - the world darker and colder, the torches, lamps and skills shining out of it; by the clock: only
    // from 20:00 to 6:00 (dusk and dawn an hour each), the computer's time. nightNow: how much now (0-100) - the
    // driver's, each frame, not the file's.
    // 0.64: the leaves sway in the wind (trees, bushes: green textures with holes)
    bool foliage = false;
    int foliageStrength = 100;  // %, 0-200
    int nightStrength = 60;  // %, 0-100; 2.6.19: the night always the clock's (its switches gone)
    // 2.7.18 (the user: «очень темно ночью ... луна светит»): moon_light - the moon lights the night silver-blue
    // (night_ps); 2.7.19: the night's main light, the map bright under it. On by default. (2.7.19: hero_light - a
    // warm pool about the player's character - gone: «так себе, его можно убрать».)
    bool moonLight = true;
    int moonStrength = 100;  // %, 0-200
    int nightNow = 0;
    // 3.0.25-beta.48 (core/sleigh summon): Ctrl+Shift+S's shift of the sleigh's clock, ms - the driver's, each frame,
    // not the file's (the 64-bit renderer and the bells go by the same)
    int sleighShift = 0;
    // 3.0.16-beta.37 (the owner: «давай дальше» - the backlog's Hallucination wave, nostalro's idea; uaRO.exe draws
    // nothing for the status, only its icon 34 and its chat line): hallucination_wave - while the character is under
    // Hallucination the world's picture sways in slow waves (heat_ps, Direct3D 12 and 11); off at first.
    // hallucinatingNow: the status on now - the driver's, each frame, not the file's
    bool hallucinationWave = false;
    bool hallucinatingNow = false;
    bool water = false;
    int waterWaves = 50;        // %, 0-100: 0 a still mirror
    int waterReflections = 50;  // %, 0-100: how much the water reflects
    int waterClarity = 50;      // %, 0-100: how deep one sees into it
    // 0.67: soft particles - the effects (skills, sparks, portals) fade where they meet the ground and the walls
    // instead of being cut along a line. On by default.
    bool softParticles = true;
    // 0.68: rim light - the torches, lamps and burning skills light the edge of a character (and of a model)
    // that faces them more: the flat sprites look round. On by default.
    bool rimLight = true;
    int rimStrength = 100;  // %, 0-200
    // (2.7.17: sky - the sky past the map's edge, its clouds and stars (0.69), and edge_land - the land past it
    // (1.18) - gone at the user's word.)
    // 0.70: motes in the air where the map has no weather - pollen drifting over the fields and the towns, dust
    // in the dungeons and the houses. On by default.
    bool motes = true;
    int motesAmount = 200;  // %, 0-200 (2.6.8: the tester's choice - at 100 all but unseen in Prontera, R-UT7AH3)
    // 0.71: the ground's relief - its picture's cracks and stones lit from one side (bump mapping from the
    // texture's brightness; the AI textures' detail the most). On by default.
    bool relief = true;
    int reliefStrength = 30;  // %, 0-200 (2.6.8: the tester's choice - at 100 the stones' tops turned gritty)
    // 0.72: reflections on the floor - indoors (polished and wet floors) and in the rain what stands on the
    // floor is reflected in it (screen-space). On by default.
    bool floorReflections = true;
    int floorReflectStrength = 35;  // %, 0-100 (in the rain 1.6 times)
    // 0.73: light in the air - the air glows about the torches, lamps and burning skills (hidden by the walls in
    // front), and on the fields rays stream from the sky past the map's edge. 0.84: off by default (too much).
    bool shafts = false;
    int shaftsStrength = 100;  // %, 0-200
    // 3.0.7-beta.5 (R-PB9EME «посмотри на скрине остались шарики»): the air glowing about the map's lamps, its hidden
    // lights and its fireflies too - balls of light in the air where no lamp is seen. Off by default: the fire's alone.
    bool shaftsLamps = false;
    // 0.74: the day going round (core/daylight.hpp): by the computer's clock the sun's shadows turn and lengthen
    // and its light warms in the morning and the evening. dayNow: the minute of the day now - the driver's, each
    // frame, not the file's (-1 off).
    bool dayCycle = false;
    int dayNow = -1;
    int clock = 0;  // 2.6.11: daylight::Clock - the computer's clock (0), or a moment the player chose
    int season = 0;  // 2.6.22: seasons::Choice - the computer's calendar (0), or a season the player chose
    int holiday = 0;  // 3.0.25-beta.6: core/holiday's - its days by the calendar (0), always (1), never (2)
    int weatherKind = 0;  // 2.6.22: weather::Choice - the map's own (0), clear, or a weather the player chose
    // 3.0.22-beta.24 (the owner 19.11 «делай 1-4», 2): [effects] timelapse_speed - Ctrl+Shift+T's minutes of the day
    // a second (core daylight::Lapse); 12: an hour in 5 s, the day in 2 minutes
    int timelapseSpeed = 12;
    // 3.0.22-beta.24 (the owner 19.11 «делай 1-4», 3): [effects] season_fade - the year changing on a map shown over
    // so many seconds (core seasons::ease): the snow lies down and melts little by little; 0: at once
    int seasonFade = 20;
    // 3.0.25-beta.35: [effects] season_drift_height - the drifts' height, % (snowdrifts::kHeightLeast-kHeightMost);
    // season_road_snow - the roads' snow as now (0), sunk (1), with banks (2) (snowdrifts::RoadSnow)
    int seasonDriftHeight = 100;
    int seasonRoadSnow = 0;
    // 0.78: bloom - the bright parts of the picture (sunlit tiles, snow, windows, fire) glow softly. 0.84: off by
    // default. (2.6.11: the filmic curve with it gone at the player's word.)
    bool bloom = false;
    int bloomStrength = 60;  // %, 0-200
    // 0.79: each region its colours (core/region_look.hpp): Payon warm and green, Niflheim cold and pale, Morroc
    // sun-bleached... 0.84: off by default.
    bool regionLooks = false;
    int regionLooksStrength = 100;  // %, 0-100
    // 0.80: footprints in the snow and the sand, dust under the feet on dry ground; a thunderstorm's lightning
    // where it rains. 0.84: both off by default.
    bool footprints = false;
    bool storms = false;
    // 0.81: grass - blades on the green ground of the fields, swaying in the wind and trodden down where the
    // characters walk. Off by default: it costs the card the most of the effects.
    bool grass = false;
    int grassAmount = 70;  // %, 0-100
    // 3.0.4-beta.35 (the user: «у людей отключается трава на слабых видеокартах»): the driver's own, in no file - the
    // grass thinned, its roots on every second row (half its work): a card weak by its memory's, and keep_fps's first
    // step before it turns anything off (effect_costs::pickToDrop)
    bool grassThin = false;
    // 3.0.24-beta.43 (the laptop's effects run; the owner: «делай оптимизации для ноута ... чтобы графика на большом
    // не пострадала»): the driver's own, in no file - a card weak by its memory: the dearest effects' lean ways - the
    // water's reflections in 10 longer steps, not 28 (15 ms of a Radeon 610M's frame in Alberta, most of it the
    // reflections), the nearest torch::kLeanLights flames lighting around (a strong card's as before)
    bool lean = false;
    // 0.82: the skills' sparks - embers rise from burning skills, glints of their colour spread from the others.
    // 0.84: off by default.
    bool skillSparks = false;
    int skillSparksAmount = 100;  // %, 0-200
    // 0.83: the world coming in from black after a new map; 0.84: off by default. (2.6.11: the film grain with it
    // gone at the player's word.)
    bool mapFade = false;
    // 2.6.10: the game's own fog (its fogparametertable: prt_fild08's light green, prontera's white) left out on the
    // fields and in the towns, where it lay as a coloured veil, thicker as the camera went back (R-P6KRQF); the
    // dungeons keep theirs (dark, hiding the void past the map). A fix, in every set.
    bool noGameFog = true;
    // 2.6.13: the server's night (its status SI_NIGHT) does not darken the picture: the game's half-dark blue light
    // left out, the time of day the clock's and the night's (win/server_night.hpp). A fix, in every set.
    bool noServerNight = true;
    // 3.0.18-beta.229 (R-H2CQCJ «негатив», the washed ground on moc_pryd05 and aldebaran): an effect's inverted texture
    // (the game's preset 6) kept to its own draw - the game never set it back, so the world after it came out a
    // negative or its ground washed white (core/states DeviceStates::dropComplement). A fix, in every set.
    bool fixNegative = true;
    // 3.0.24-beta.146 (the testers' «опять квадрат», R-QVKRKE): a sprite frame added as light (Assumptio's glow of the
    // body and the head) drawn with the texture preset 0 - the game leaves it the one a skill effect's face had before
    // in its pool, the quad's see-through texels then the vertex colour (core/effect_exe presetLeftOver; win/
    // effect_hook). A fix, in every set.
    bool fixGlowSquare = true;
    // 3.0.26-beta.24 (the owner 14.12: the Blessing Master's Assumptio - its icon, no glow): the glow kept as the
    // status comes after the skill's cast - a buffer NPC's order (skilleffect, then sc_start); the game takes the
    // glow off as the status comes on (core/assumptio_exe; win/assumptio_patch). A fix, in every set.
    bool fixAssumptioGlow = true;
    // 0.84: round characters - the torches' light across a character as if it were round (0.79 with the rim light;
    // now its own switch). Off by default.
    bool roundLight = false;
    // (2.7.10: appear - monsters, characters, NPCs and items fading in where they came into view - gone at the
    // user's word.)
    // 0.94: ripples - rings on the modern water where characters and monsters step (Direct3D 12). Off by default.
    bool ripples = false;
    // 0.95: glint - a card lying on the ground sparkles now and then (core/glint.hpp). Off by default.
    bool glint = false;
    // 0.96: hit_flash - a monster hit flashes white for a moment (core/hit_flash.hpp, win/hit_hook.cpp). Off by
    // default.
    bool hitFlash = false;
    // 3.0.16-beta.7 (the owner: «делай все» - a death's flash): death_flash - a monster dying (its «_die» sound)
    // flashes brighter and longer than a hit (core/hit_flash.hpp). Off by default.
    bool deathFlash = false;
    // 3.0.16-beta.13 (the owner's pick 15 of «20 идей»): body_tints - Fury a warm red, Steel Body cool steel added
    // over its body (core/afterimage, Device7). (.13's afterimages behind a fast hero gone in .14: «убери».)
    bool bodyTints = false;
    // 0.97: wet_ground - where it rains the ground is darker and puddles mirror the world (floor_reflect_ps, Direct3D
    // 12). Off by default.
    bool wetGround = false;
    // (2.7.10: flare - the sun's flare where the sky showed towards the sun - gone: the camera looks down at the
    // ground, the sky is hardly ever in the picture.)
    // 1.7: the living world, trees: tree_volume - a crown lit as a round shape (its side to the sun lighter);
    // leaf_light - the leaves on the crown's sunward edge lit through; tree_tints - each tree a shade of its
    // own, autumn colours in autumn, rime in Lutie. Off by default. (2.6.22: dapple - the sun's spots in the trees'
    // shadows - gone: it drew nothing since the sun's shadows went in 2.1.4. 2.7.10: gusts - a band of wind across the
    // grass and the woods - gone: the tester could not see it.)
    bool treeVolume = false;
    bool leafLight = false;
    bool treeTints = false;
    // 1.7.1: the living world, the ground: flowers in the grass, dew on it in the morning (with grass); a low morning
    // fog (2.6.8: on its own, the haze gone); sand drifting over the desert, snow glittering, damp caves' walls
    // glistening. Off by default.
    bool flowers = false;
    bool dew = false;
    bool morningFog = false;
    bool sandDrift = false;
    // (2.7.45: snow_sparkle gone - after three rounds in Lutie its glints were hardly seen; the user: «может уберем»)
    bool wetWalls = false;
    // 3.0.25-beta.3 (Reddit 9.12, a player's remake: «created paths connecting the map portals»; the owner «бери
    // все»): the paths trodden between a map's warps (core/trodden_paths) where the grass grows - the ground's tint on
    // them (ground_life_ps) and the grass thinned on them, each a box of its own. Off by default.
    bool troddenPaths = false;
    bool troddenGrass = false;
    // 1.7.2: the living world, the water (with water): swamp - a swamp's bubbles and mist. Off by default. (2.7.2: the
    // fish under the surface and the surf - its swash and the wet sand above it - gone at the user's word: too faint
    // to be seen; the foam along the shore stays the water's own, water_foam.)
    bool swamp = false;
    // 1.7.3: the living world, creatures and particles (core/critters.hpp, Direct3D 12): butterflies and dragonflies,
    // leaves falling from the crowns, embers from the fires, splashes, the caves' drips, bubbles and light under the
    // sea. Off by default. (2.7.45: breath in the cold gone with the snow's glints - hardly seen, the user's word.
    // 3.0.25-beta.41: the birds pecking on the ground gone - the owner 11.12 «утки на снегу не очень смотрятся. давай
    // вообще утки убери чтобы их вообще небыло как анимации».)
    bool butterflies = false;
    bool nightFireflies = false;  // 2.6.11: fireflies over the grass from dusk to dawn
    bool firefliesLight = true;   // 2.7.18: night_fireflies - each lights the ground under it a little
    bool moonBeams = true;        // 2.7.20: moon_light - its beams on the ground, drifting
    bool leafFall = false;
    bool embers = false;
    bool splashes = false;
    bool caveDrips = false;
    bool underwater = false;
    // 1.8: the remaster's first step, the materials: each texture of the ground and the models gets its relief, height
    // and gloss, made on the card from its picture; the sun lights them, smooth stone glints, the ground's
    // repeats hidden under large patches; with the remaster (tier) also its depth (parallax). Off by default.
    int tier = 0;  // 1.8: [effects] tier - 0 auto (by the card), 1 classic+ (any card), 2 remaster (a strong one)
    bool materials = false;
    int materialsStrength = 50;  // %, 0-200 (2.6.6: the tester's choice, 100 looked pressed into the stone)
    // 1.9: the remaster's ground: ground_seams - where two cells of the ground with different textures meet, the line
    // between them wanders over the world instead of running along the cells (core/seams.hpp). Off by default.
    bool groundSeams = false;

    // 1.15: the remaster's smooth hills (core/hills.hpp, shaders.cpp hillLight): the ground lit by its corners'
    // averaged normals, not cell by cell - the sun lights the slopes smoothly. Off by default.
    bool smoothHills = false;
    int smoothHillsStrength = 60;  // %, 0-200
    // 3.0.4-beta.10 (the user: «сделай 1»), own_ground: the own world's prototype - the ground drawn from the map's
    // .gnd (core/terrain.hpp: smooth, its textures in full colour, no cut at the far plane) in place of the game's
    // cells (gpu/own_ground.cpp, Direct3D 12)
    bool ownGround = false;
    // 3.0.4-beta.14 (the user chose «Дома и деревья вдали»), a part of own_ground: the map's houses, trees and
    // rocks from its files (core/own_models.hpp) past the game's far plane, where it cuts them off
    bool ownFarModels = true;
    // 3.0.20-beta.23 (the owner's «берем», item 1), a part of own_ground: its vertices kept on the card and put there
    // by ground_vs (core/own_ground_card.hpp) - the processor only picks the chunks in view; off: put by the processor
    bool ownGroundCard = true;
    // 3.0.20-beta.34 (the owner's «6,7,8,9», 8): the leaves of the models drawn by the renderer (view3d own_models)
    // from the card - their faces where the models' are, a tree's sway and look worked out once from its box (leaf_vs);
    // off: laid out by the processor face by face, as before 3.0.20-beta.33
    bool leavesCard = true;
    // 1.16: the remaster's world reflections (mirror.cpp): the last frame's opaque world turned over the water's
    // level, read by water_ps where the picture has nothing to reflect. Remaster mode. Off by default.
    bool worldReflections = false;
    // 1.17: living characters (shaders.cpp spriteLight): a character's sprite lit by the sun from its silhouette's
    // sides, a warm rim towards it; with Real sun shadows darker in a house's or a crown's shadow. Off by default.
    bool spriteLight = false;
    int spriteLightStrength = 100;  // %, 0-200 (2.6.4: the body's light, seen at 100; the old rim was 60)
    // 1.20: the year on the whole map (core/seasons.hpp) and the rain's wet on the walls and roofs
    // (ground_life_ps). Off by default.
    bool seasons = false;
    bool rainWet = false;
    // 1.21: windows at night (material_ps finds the panes, shade() lights them): the houses' windows glow warm as
    // the night comes. Needs the materials. Off by default.
    bool nightWindows = false;
    // 1.22: one wind for the whole world (core/wind.hpp): the grass, the leaves, the sand, the rain, the snow and the
    // clouds go its way, which turns slowly, its strength coming and going. Off by default.
    bool sharedWind = false;
    // 1.23: dust in the light (weather_ps): indoors the motes show where light falls - the beams, the torches - and
    // hardly in the dark. Needs the motes. Off by default.
    bool litDust = false;
    // 2.4.1: 1.10's and 2.0's new trees (new_trees, anime_trees) are gone - the player keeps the game's own trees.
    // 2.4: the parts of what an effect draws, each a box of its own under it (the Effects page, the game's console) -
    // on, as each was drawn before; its effect off, it is off too. 1.9.8's pebbles (ground_clutter) are gone: specks
    // a few pixels across over every paved square, as were the seasons' leaves on the ground.
    bool waterFoam = true;      // water: the foam along the shore
    bool waterGlints = true;    // water: the sun's glints on the waves
    bool caustics = true;       // water: the light the waves focus on a shallow bed
    bool waterfalls = true;     // water: the waterfalls the maps' makers placed (0.65)
    bool stepDust = true;       // footprints: the dust a step lifts on dry ground
    // 3.0.25-beta.42 (the owner 11.12, the footprints page's 2: «так норм»): footprints: each its own by how it goes
    // (core/gait) - a hopper's dents, a crawler's furrow, a flyer's none; off, everybody's feet as before
    bool footprintsByGait = true;
    bool seasonSnow = true;     // seasons: winter's snow on what faces up
    bool seasonGrass = true;    // seasons: the green ground drier in autumn, greener in spring
    // 3.0.25-beta.4 (the owner 9.12 «делай все, все нравится» - the seasons page's 2, 3, 7): under the season's snow
    // the map's painted roads packed, the paths between its warps trodden in it, snow on the trees' tiers
    bool seasonRoads = true;     // seasons: the roads as packed snow
    bool seasonPaths = true;     // seasons: the paths between the warps trodden in the snow
    bool seasonTreeSnow = true;  // seasons: snow on the pines' tiers and the crowns' tops
    // 3.0.25-beta.5 (the owner 9.12 «делай все» - the seasons page's 5, 12-19): the winter's air, water and day
    bool seasonSnowfall = true;  // seasons: a snowfall by the schedule; in winter the rain falls as snow
    bool seasonDrifts = true;    // seasons: the snow builds up while it falls and melts after; March's thaw
    bool seasonBlizzard = true;  // seasons: a heavy winter's blizzard now and then while the snow falls
    bool seasonIce = true;       // seasons: the lakes and rivers frozen
    bool seasonFalls = true;     // seasons: the waterfalls frozen
    bool seasonSea = true;       // seasons: the winter's sea greyer and calmer, slush by the shore
    bool seasonSky = true;       // seasons: the 3D view's winter sky and the far land under snow
    bool seasonShortDay = true;  // seasons: the winter's day shorter by the computer's clock
    bool seasonCool = true;      // seasons: the picture a little cooler while the snow lies
    // 3.0.25-beta.15 (the owner 10.12, the winter page's 5 and 6 «сразу»): on with the winter
    bool seasonFlurries = true;  // seasons: a light snow between the snowfalls (weather::flurryFor)
    bool seasonLight = true;     // seasons: Lutie's winter light - lilac shades, a brighter, cooler light
    // 3.0.25-beta.6 (the seasons page's 20-25): the towns' winter and the holiday
    bool seasonRoofs = true;       // seasons: the roofs white under the snow, their edges drawn
    bool seasonWindows = true;     // seasons: the windows lit at dusk in winter (night_windows)
    bool seasonWind = true;        // seasons: the winter's wind, birds and insects quiet, brooks lower (ambience)
    bool seasonCrunch = true;      // seasons: the steps crunch on the snow
    bool holidayGarlands = true;   // seasons, the holiday: coloured lights along the towns' roofs
    bool holidayTree = true;       // seasons, the holiday: Lutie's tree on Prontera's square
    bool holidayFireworks = true;  // seasons, the holiday: the new year's fireworks
    // 3.0.25-beta.21 (RO Classic+ 9 - the owner 10.12 «нужно сделать так чтобы эту функцию можно было включать и
    // выключать»), each its own box; 3.0.25-beta.26 (the owner 10.12 on the test page's 1: «включай»): on by
    // default as the garlands and the tree - with the seasons, on the holiday's days
    bool holidaySnowmen = true;  // seasons, the holiday: Lutie's snowmen and gifts round Prontera's fountain
    bool holidayMusic = true;    // seasons, the holiday: Prontera's tune as Lutie's (win/sound_hook)
    // 3.0.25-beta.46 (the owner 12.12 «делай 1,4,5,6» - the Christmas ideas' 4): the same tree on the squares of
    // five more towns (core/holiday_tree) - its own box, off until he looks
    bool holidayTownTrees = false;  // seasons, the holiday: Lutie's tree in Payon, Geffen, Alberta, Aldebaran, Juno
    // 3.0.25-beta.46 (the Christmas ideas' 5): the first star of the Holy Supper in the 3D view's sky from dusk on
    // 24.12 (core/holiday firstStarOn, view3d::firstStarPart) - its own box, off until he looks
    bool holidayStar = false;  // seasons, the holiday: the first star on Christmas Eve
    // 3.0.25-beta.46 (the Christmas ideas' 6): the characters with nothing on top of the head in the game's Santa Hat
    // in the holiday's days, on this client alone (core/holiday_hats, win/holiday_hats) - its own box, off until he
    // looks
    bool holidayHats = false;  // seasons, the holiday: Santa hats on the characters
    // 3.0.25-beta.46 (the Christmas ideas' 1): Santa's sleigh across the 3D view's night sky in the holiday's days -
    // Lutie's model, its reindeer and Santa, its bells (core/sleigh, win/gpu/sleigh, win/sound_engine) - its own box,
    // off until he looks
    bool holidaySleigh = false;  // seasons, the holiday: Santa's sleigh in the night sky
    bool holidaySleighTrail = true;  // its golden trail (a part of it: on, as it was drawn)
    bool holidaySleighBells = true;  // its bells (a part of it, with the world's sounds: on)
    // 3.0.25-beta.7 (the seasons page's 10, 11, 26-28): spring's blossom, the bright autumn, the winter's interface,
    // its login screen (and the launcher's), its minimap - each its own box under the seasons
    bool seasonBlossom = true;  // seasons: some crowns in bloom in spring, whole, white to pink (core/trees)
    bool seasonAutumn = true;   // seasons: most crowns turned whole, the grass drier, the 3D grass yellow
    bool seasonUi = true;       // seasons: snow along the game windows' tops, frost in their corners (Dec-Feb)
    bool seasonLogin = true;    // seasons: snow falling on the login screen and over the launcher's winter picture
    bool seasonMinimap = true;  // seasons: the minimap's and the big map's picture whiter while the snow lies
    // 3.0.25-beta.13 (the owner 9.12 «Зимние мелочи (по умолчанию выключены): сосульки по карнизам — поиск карнизов
    // уже есть от гирлянд; пар изо рта на морозе»): off until chosen
    // 3.0.25-beta.15 (the owner 10.12 «да»): on by default (settings::winterBitsOnce on once for every install)
    bool seasonIcicles = true;  // seasons: icicles along the towns' eaves while the snow lies (core/garlands)
    bool seasonBreath = true;   // seasons: the characters' breath where the snow lies outdoors (core/breath)
    // 3.0.26-beta.19 (the owner 14.12: «у снайпера под асумтио на картах со снегом не видно асумтио»): Assumptio's
    // glow laid over in gold where the winter's snow lies (core aicopy::tintOnSnow; 3.0.26-beta.22 alone light blue).
    // 3.0.26-beta.23 (the owner 14.12 «давай»): on by default (settings::seasonHaloOnce on once for every install)
    bool seasonHalo = true;
    // 3.0.25-beta.14 (the owner 9.12 «1 делай»): the game's own sakura (its data\etcinfo.txt's - Prontera's, Payon's
    // archers' village's all year) in its land's spring alone (core/game_weather)
    bool seasonSakura = true;
    // 3.0.25-beta.35 (the owner 11.12 on the drifts page /docs/snow-drifts/: «рандомно ... где-то много, где-то мало»,
    // the posts «да», the trees «делаем», the road «опционально», the ripples «надо», the height «чтобы менялась»):
    // the winter's drifts (core/snowdrifts), each part its own box - off until chosen
    bool seasonSnowdrifts = false;   // seasons: drifts by the walls, round the trees, the rocks and the cliffs
    bool seasonDriftPosts = false;   // seasons: snow heaped round the posts' and the lamps' feet
    bool seasonSnowRipples = false;  // seasons: the wind's ripples on the open snow
    // 3.0.25-beta.44 (the owner 11.12 on the ripples a map showed with going a few seconds later, «прикольно» - «1»):
    // off until chosen
    bool seasonRoadRipples = false;  // seasons: the ripples over the packed roads and paths too
    bool pollen = true;         // motes: under the open sky
    bool indoorDust = true;     // motes: in the dungeons and the houses
    bool rainSplashes = true;   // weather: the rain's rings on the ground
    bool overcast = true;       // 3.0.29-beta.18: weather: the 3D view's sky grey while it rains, no hard sun
    bool thinDungeonFog = true;  // 3.0.29-beta.18: no_game_fog: a dungeon's fog from above thinner
    bool sandstorm = false;     // 3.0.22-beta.23 (the owner 19.11 «возьми»): weather: the sand's storm now and then
    bool desertHeat = true;     // heat: far off in the desert
    bool skyRays = true;        // shafts: the rays from the sky over the fields
    bool treeSeasons = true;    // tree_tints: autumn's golden crowns, Lutie's rime
    bool dragonflies = true;    // butterflies: the dragonflies over the water
    // 3.0.22-beta.30 (the owner's video session: the sky black a moment after Pause): Pause's - every effect off for
    // now, the renderer keeping the map's own ground however long it lasts (effectsHeld)
    bool held = false;
    bool operator==(const EffectSettings& o) const;
    bool operator!=(const EffectSettings& o) const { return !(*this == o); }
};
// Pause (the compare key): the game's own picture - every effect off.
EffectSettings effectsOff();
// 3.0.22-beta.30: Pause's own - effectsOff, held
EffectSettings effectsHeld();
// 0.46.1: one of the effects the Direct3D 12 renderer draws itself is on (all but the aura's and the skills'
// softness, which the game's draws get on their way).
bool drawnByRenderer(const EffectSettings& e);
// 0.63: how much night now (0-100, EffectSettings::nightNow) at this time of day: its strength from 20:00 to 6:00 -
// rising from 20:00 to 21:00, fading from 5:00 to 6:00 (2.6.19: always by the clock, «Часы» the master).
int nightAmount(const EffectSettings& e, int hour, int minute);
// 2.6.11: dayNow and nightNow by the clock the player chose ([effects] clock) or the computer's (localMinute);
// 2.6.19: «От сервера» the server clock's minute (daylight::ServerClock; below 0 nothing heard)
// 3.0.25-beta.5 (item 18): `shortDay` - the winter's short day on the computer's clock (daylight::winterMinute)
void applyClock(EffectSettings& e, int localMinute, int serverMinute = -1, float shortDay = 0.0f);
// 3.0.22-beta.24: Ctrl+Shift+T's minute (core daylight::Lapse) in the clock's place - the day and its night by it
void applyLapse(EffectSettings& e, int minute);

// uaro-graphics.ini. Unknown keys and values that do not parse leave the default in place.
// 0.91: [sound] - the game's sound through the driver (core/sound_mix.hpp, win/sound_hook.cpp)
struct SoundSettings {
    int rate = 44100;     // rate: 0 the game's (22050 Hz at most), 44100 or 48000
    bool voices = true;   // voices: the most sounds at once the game holds (48)
    int background = 30;  // background: % of the volume while the game is not in front (100 = as it is)
    bool limiter = true;  // limiter: a crowd's sounds made quieter together
    int stereo = 60;        // 0.92, stereo: % of the way to the left or right a sound beside the player goes
    bool stereoFlip = false;  // stereo_flip: left and right the other way round (3.0.11-beta.301: on the page)
    bool steal = true;      // steal: all samples busy - the quietest stopped for a new sound
    bool crossfade = true;  // crossfade: the music's pieces change over 1.5 s
    bool engine = false;    // 1.1, engine: the sounds at a place by the driver's engine (XAudio2): around the player
    int reverb = 60;        // reverb: the place's reverberation with the engine, 0-100
    bool headphones = true;  // 1.2, headphones: Windows' spatial sound (Sonic, Atmos) when it is on in Windows
    bool duck = true;        // 1.3, duck: the music quieter (to 65 %) while many sounds play at once
    // 3.0.4-beta.1, output: the Windows output device it plays on (its endpoint id; "" - auto: as in Windows;
    // core/audio_output.hpp)
    std::string output;
    // 3.0.4-beta.7, ambience: the maps' own sounds - birds, brooks, waves, the wind (core/ambience.hpp); off as new
    // things ship; ambience_volume - their share of the game's effects' volume (%)
    bool ambience = false;
    int ambienceVolume = 60;
};

// 3.0.4-beta.3, [notify] (core/notify.hpp): a game window behind others tells of these - on, then each kind
struct NotifySettings {
    bool on = true;
    bool whisper = true, party = true, trade = true, guild = true, friendAsk = true, death = true;
    // 3.0.7-beta.6 (the user chose 1, 5, 6, 7, 8, 9, 10): an attack on the character (once, again after a calm), a
    // buff ending (buffSeconds before), one of the party near dead or under partyHp per cent, the party's and the
    // guild's chat, the character's name said near, the server gone; sound - Windows' own with each notification
    bool attack = true, buffEnding = true, partyDeath = true, partyLowHp = true, partyChat = true, guildChat = true,
         mention = true, disconnect = true, sound = true;
    int buffSeconds = 10, partyHp = 30;
    // 3.0.7-beta.7 (the user: «надо сделать чтобы когда хп и сп восстановились»): HP and SP both back to
    // recoveredPercent of their most
    bool recovered = true;
    int recoveredPercent = 100;
    bool reportAnswer = true;  // 3.0.9-beta.4: the developer answered a report (the game's card when in front)
};
// [notify]'s boxes by their ini words (3.0.7-beta.6: one list for the file, the configurator and the live update)
struct NotifyBox {
    const char* key;
    bool NotifySettings::*field;
};
extern const NotifyBox kNotifyBoxes[];
extern const size_t kNotifyBoxCount;
constexpr int kBuffSecondsLeast = 3, kBuffSecondsMost = 60, kPartyHpLeast = 10, kPartyHpMost = 90;
constexpr int kRecoveredLeast = 50, kRecoveredMost = 100;
// 2.6.17: [connection] - the legacy client's way onto a map (core/map_entry.hpp, win/map_entry_hook.hpp)
struct ConnectionSettings {
    bool patientEntry = true;  // patient_entry: wait for the map up to a minute, a failed connect made again
    bool entryPause = true;    // entry_pause: after a failed entry the next selection waits till the map forgets it
    // 3.0.22-beta.3 (idea 2): auto_relogin - after a network drop on a map the game logs in again by itself
    // (core/net_reconnect: a countdown, Esc cancels; «Полиця»'s login and character)
    bool autoRelogin = true;
    // 3.0.27-beta.9 (#289, RO Classic+'s tcpmaxrt.c; the owner 16.12 «можно», «приступай»): patient_link - the map's
    // socket waits up to netwatch::kPatientLinkSeconds for the server's acknowledgements (TCP_MAXRT) before Windows
    // drops the connection (its own gives up after ~21 s; the server keeps a silent session 60 s) - win/net_watch
    bool patientLink = true;
};

struct Config {
    Api api = Api::D3d12;
    // Part 3 (test): [renderer] bridge = 1 draws in the 64-bit process uaro-render64.exe; bridge_present = auto,
    // window or composition (how its picture reaches the game's window); bridge_dpi_scale = 1 scales a composition
    // surface for Windows scaling of the game's window.
    bool bridge = false;
    std::string bridgePresent = "auto";
    // 3.0.4-beta.8: [renderer] bridge_wine = 1 - the 64-bit renderer under Wine too (core/platform.hpp; a try)
    bool bridgeWine = false;
    // 0.50.2: [renderer] gpu - the name of the graphics card to draw on (Windows' own, as the Renderer page lists
    // them); "" (auto): the fast one of several (core/gpu_order.hpp).
    std::string gpu;
    // 3.0.19-beta.9 (R-T8FGMM): [renderer] cross_present = 1 - Direct3D 12's frames shown through the card the game's
    // monitor hangs off when it is another one (gpu/cross_present.cpp); the present watch turns it on by itself
    bool crossPresent = false;
    // 3.0.27-beta.9 (#290, RO Classic+'s gpuprio.c): [renderer] gpu_priority = 1 - the 64-bit renderer's process asks
    // the card's scheduler for HIGH while the game is in front, NORMAL behind (core/gpu_priority, host/gpu_priority);
    // off till measured with OBS recording
    bool gpuPriority = false;
    // 0.51: [report] auto - a report to the developers (uaro.kiev.ua) when a game ended badly: the settings app's
    // watcher, started by the driver, sends it after the game (core/report_upload.hpp).
    bool reportAuto = false;
    // 3.0.20-beta.60 (the owner: «клиент выбрасывает с дисконнектом, надо его отловить ... отправлять отчёт на
    // сервер»): [report] disconnects - a connection to the game's servers lost: its trail (core/net_trail.hpp - the
    // connections, how each ended, the servers' notices; no login, no words) sent by the settings app by itself;
    // with [report] auto the logs go with it
    bool reportDisconnects = true;
    // 2.2.1: [stats] send - the anonymous statistics of the settings played with (core/usage.hpp), asked once by the
    // settings app; id - this installation's random number there (no name, no login)
    bool statsSend = false;
    std::string statsId;
    // 2.9: [pad] enabled - uaRO Pad, a part of the driver now, mounted at the game's start (src/pad); on by default.
    // Its own [general] enabled in uaro-pad.ini is the in-game switch (Back).
    bool padEnabled = true;
    // 2.11: [launcher] direct_start - a direct start of uaRO.exe plays at once instead of opening «Гра»
    bool directStart = false;
    // 3.0.1-beta.5: [client] cps, bink - our own libraries in place of the game's old ones (core/client_libs.hpp),
    // each on by default; off puts the game's own back (the settings app, with the game closed)
    bool clientCps = true, clientBink = true, clientIjl = true;  // 3.0.1-beta.6: ijl
    bool clientExe4gb = true;  // 3.0.22-beta.44: uaRO.exe large address aware (4 GB on a 64-bit Windows)
    bool clientMss = true;  // 3.0.1-beta.7: mss32.dll, put in only where XAudio2 2.9 is
    // 3.0.1-beta.8: [client] roext - ROExt's work (the client's dinput8.dll) in the driver, the DLL moved aside;
    // [roext] its settings (core/roext.hpp), dinput8.ini's brought over by the installer
    bool clientRoext = true;
    roext::Settings roext;
    gamewindow::Settings gameWindow;  // 3.0.29-beta.33: [display] window_lock ... game_height, [roext]'s before
    // 3.0.3-beta.2 (the user, several game windows at once): [windows] title_name - the character's name in the game
    // window's title; remember_place - each character's window (a framed one) where it was put (core/window_places)
    bool windowTitleName = true, windowRememberPlace = true;
    // 3.0.3-beta.3: others_light - a game window while another one is the main (in front, or the last in front) drawn
    // light (core/light_mode); others_music - its music too (off: the main window's alone)
    bool windowOthersLight = true, windowOthersMusic = false;
    bool windowOthersSounds = false;  // 3.0.3-beta.9: others_sounds - their sounds too (off: the main window's alone)
    int windowStartCount = 1;  // 3.0.4-beta.4: start_count - the game windows the settings app's «Грати» starts (1-8)
    // 3.0.3-beta.6: switch_keys - the keys that switch the game windows (core/game_windows)
    WindowKeys windowKeys = WindowKeys::All;
    // 3.0.3-beta.8: [panel] - the game windows' panel in the game's picture (core/window_panel, win/window_panel):
    // show; layout - its cards in a row or a column; size - % over the game's interface scale (75-150); opacity (40-100
    // %); hidden (Ctrl+Alt+0, its cross) and place ("x y", core/window_panel's Place; "" its first place) written by
    // the driver
    bool panelShow = true, panelHidden = false;
    // 3.0.11-beta.1: [interface] minimap - the new interface's minimap prototype (stage 1): the game's own hidden, the
    // driver's panel in its corner with the player's cell (core/minimap_proto)
    bool newMinimap = true;  // 3.0.11 (the owner before the release: «Включить всем») - the new interface for all
    // 3.0.11-beta.6: [interface] minimap_npcs / minimap_warps / minimap_mobs - its hints from the game's reference
    // (core/reference_index): the NPCs as dots, the warps to other maps as rings, the map's monsters under it
    bool minimapNpcs = true, minimapWarps = true, minimapMobs = true;
    // 3.0.11-beta.119 (R-5Z6J2S): [interface] minimap_kafra / minimap_party - the Kafras and the party's faces, each a
    // layer of its own (core/minimap_proto Layer), switched on the maps themselves too
    bool minimapKafra = true, minimapParty = true;
    // 3.0.11-beta.187 (the tester took it for the character's sight): [interface] minimap_view - the camera's fan round
    // the minimap's arrow (core/minimap_proto Scene::viewFan)
    bool minimapView = true;
    // 3.0.11-beta.222 (the tester: «togle в налаштуваннях старий \ новий стиль»): [interface] minimap_classic - the
    // minimap's marks as round dots in the game's colours (core/minimap_proto Scene::classicMarks)
    bool minimapClassic = false;
    // 3.0.11-beta.236 (the concept «Блок персонажа»: «внизу экрана показывать опыт… включить»): [interface]
    // exp_bars - the base's and the job's experience as thin bars along the screen's bottom (win/exp_bars)
    bool expBars = true;
    // 3.0.11-beta.237 (the owner: «над мобом было типа + столько то опыта»): [interface] exp_gain - a kill's experience
    // rising over the monster, and its label by the bars (win/exp_gain)
    bool expGain = true;
    // 3.0.11-beta.240 (the chat concept, stage 1): [interface] chat_fade - idle seconds before the chat's ground fades
    // (12, 30; 0 never)
    int chatFade = 12;
    // 3.0.13-beta.3 (the owner's pick 24 of «50 идей»): [interface] chat_party, chat_guild, chat_own, chat_others -
    // the chat's colours by name (core/chat_panel chatColour), "default" the chat's own
    // 3.0.13-beta.3 (the owner's pick 28): [interface] chat_log - the chat's lines into uaro-graphics\chat-logs, a
    // file a day; off unless asked (whispers stay on the disk)
    bool chatLog = false;
    // 3.0.13-beta.12 (the owner's pick 21): [interface] long_chat - the field takes 234 letters, sent in pieces
    bool longChat = true;
    // 3.0.26-beta.3 (the chat's way B, stage 2 - docs/superpowers/specs/2026-12-13-chat-b-design.md): [interface]
    // chat_own_line - the chat's own input line (core/chat_line) and one owner of the keys (core/chat_keys); 0 the
    // game's hidden field as before
    bool chatOwnLine = true;
    // 3.0.26-beta.5 (stage 4; the owner 13.12: «Б», the default «Класичний»): [interface] chat_look = classic |
    // modern - the original's strip (its lines as the game wrote them, a white line with the whisper's name field and
    // two round buttons, ▲ ▼), or the card as before
    ChatLook chatLook = ChatLook::Classic;
    // 3.0.26-beta.6 (stage 5a): [interface] chat_mention - one's own name in another one's line: 0 nothing, 1 a gold
    // mark, 2 the mark and a soft chime; chat_times - «14:32» before each line (its time shown on a hover either
    // way); chat_person_tabs - a tab for each one whispered with (four at most)
    int chatMention = 2;
    bool chatTimes = false, chatPersonTabs = true;
    // 3.0.26-beta.8: [interface] chat_events_one_row - the events (the experience, the loot, the game's short lines)
    // in «Усі» one faint row each, as 3.0.26-beta.4-7 had them; off (by default): whole, in their own colours
    bool chatEventsOneRow = false;
    // 3.0.26-beta.14 (the owner 13.12: «активируешь режим кнопкой, например микрофончик и все что говоришь падает в
    // чат»): [interface] chat_voice - a microphone button at the chat's own line: on, what is heard goes into the line
    // and is sent in 2 s (Esc cancels; win/voice_input); off by default (it needs a microphone). 3.0.26-beta.16 (the
    // owner: «А, но только если мы активируем эту опцию в настройках и там предлагаем скачать модель»): heard on the
    // PC by Whisper (uaro-voice.exe), its model downloaded from the option's row. chat_voice_language - "" auto (each
    // phrase's own of the three), "uk", "ru", "en"
    bool chatVoice = false;
    std::string chatVoiceLanguage;
    std::string chatParty = "default", chatGuild = "default", chatOwn = "default", chatOthers = "default";
    // 3.0.11-beta.120 (the owner: «карта ... какаято не красивая»): [interface] minimap_style - the minimap's and the
    // big map's picture: the game's own, or «Схема» drawn from the server's walkable cells (core/minimap_proto
    // schemePixels); switched on the maps themselves too
    MapStyle minimapStyle = MapStyle::Picture;
    // 3.0.11-beta.122 (the network ideas, 7): [interface] net_badge - the round trip to the map server on the
    // minimap's bar (win/net_watch): a dot green, amber or red, a stall in red
    bool netBadge = true;
    // 3.0.11-beta.123 (the network plan's step 3): [interface] smooth_fixes - the server's position fixes (0x0088) of
    // 1-3 cells glided to instead of jumped (win/net_smooth)
    bool smoothFixes = true;
    // 3.0.11-beta.130 (the network plan's step 5; the owner «делаем»): [interface] predict_walk - the character's walk
    // told at the click and the server's answer joined to it (core/net_predict, win/net_predict); off (3.0.21-beta.16:
    // a setting of «Мережа», no longer a trial)
    bool predictWalk = false;
    // 3.0.11-beta.33: [interface] minimap_way - the way followed drawn on the ground (win/ground_way): as footprints
    // (the owner: «такими типа следами типа шажков»), as the strip of 3.0.11-beta.31, or not
    WayOnGround minimapWay = WayOnGround::Steps;
    // 3.0.11-beta.72 (the owner: «сами картинки карт маленькие и не аккуратные»): [interface] minimap_hd - the map's
    // picture four times bigger when the game has one (the AI pack's, the old client's texture_x4.zip); on
    bool minimapHd = true;
    // 3.0.11-beta.74 (the owner: «иконки скилов, предметов, и всего остального также по возможности грузить в текстур
    // которые обработаны»): [interface] pack_icons - the panels' icons (skills, items, status icons) from the AI
    // texture pack when it has them (win/pack_pictures); on
    bool packIcons = true;
    // 3.0.11-beta.77 (the owner: «чтобы без быстрых кнопок можно было двигать, чтобы сразу все мышкой»): [interface]
    // lock_layout - the new interface's parts kept where they are: no dragging, no sizing grip (win/hud_edit); off
    bool lockLayout = false;
    // 3.0.27-beta.14 (RO Classic+ idea 11: «Раскладки интерфейса. Сетка и прилипание в «Interface layout»; заглушки для
    // частей, которых сейчас нет; сохранить и передать раскладку файлом; своя раскладка для геймпада, включается сама;
    // с геймпадом всё на четверть крупнее»): [interface] layout_grid - «Розміщення інтерфейсу»'s grid the parts stand
    // on, layout_grid_step game pixels apart (8-64); layout_placeholders - a frame for each part not on the screen yet;
    // layout_file - the layout's file last saved or taken (uaro-graphics\ui\layouts); pad_layout - the controller's
    // own layout while it is played with; pad_bigger - the interface a quarter larger then (core/pad_layout). Off
    bool layoutGrid = false;
    int layoutGridStep = 32;
    bool layoutPlaceholders = false;
    std::string layoutFile;
    bool padLayout = false;
    bool padBigger = false;
    // 3.0.11-beta.78 (the owner: «на панели скилов не те скилы появляются, с других аккаунтов, плюс появляются те
    // которых на чаре нету»): [interface] hotbar_per_character - each character's own hotkeys bar, kept by the driver
    // (the game keeps one by the selection screen's place, every account's alike - win/hotbar); on
    bool hotbarPerCharacter = true;
    // 3.0.11-beta.125 (the owner: «когда играю арчером, есть стрелы, и не видно сколько осталось ... чтобы словить
    // момент когда они заканчиваются»): [interface] hotbar_ammo - the ammo worn and how many left on a pill over the
    // hotbar (core/hotbar_panel Ammo, win/ammo_watch); on
    bool hotbarAmmo = true;
    // 3.0.27-beta.15 (RO Classic+ idea 12: «Несколько панелей умений: до 4, всего 40 ячеек, у каждой форма и место;
    // кнопка комплекта экипировки на панели»): [interface] hotbar_next, hotbar_third - the rows F12 would bring next
    // on bars of their own; hotbar_own - 13 own cells past the game's 27 (core/hotbar_bars Own); each its shape
    // (hotbar_*_shape: row, column, block - core/hotbar_panel Shape) and its place («Розміщення інтерфейсу»);
    // hotbar_sets - the gear sets' chips on the bar (win/hotbar); all off
    bool hotbarNext = false, hotbarThird = false, hotbarOwn = false, hotbarSets = false;
    std::string hotbarNextShape = "row", hotbarThirdShape = "row", hotbarOwnShape = "row";
    // 3.0.27-beta.16 (RO Classic+ idea 22: «щелчок за краем — к выходу, потом дальше в ту же точку»): [interface]
    // edge_walk - a click past the map's edge walks to the exit on that side, then on to the same spot on the next map
    // (core/edge_walk, win/edge_walk); off
    bool edgeWalk = false;
    // 3.0.21-beta.12 (the owner: «думаю также пора кнопку в интерфейс с 3д режимами вставить»): [interface]
    // view3d_buttons - the 3D view's two icons in the character block's second row (core/closed_windows Own::Behind,
    // Own::Eyes); on
    bool view3dButtons = true;
    // 3.0.27-beta.86 (F208: the game's own blue «UP» pictures in the screen's bottom corners after a new level):
    // [interface] level_marks - our small buttons beside the character block's small views instead (core/char_block
    // Mark); off - the game's pictures; on
    bool levelMarks = true;
    // 3.0.27-beta.89 (the owner 27.12: «чтобы в начале человеку было понятно что ему делать»): [interface] next_step -
    // «Что дальше», the newcomer's card from the first steps to a first profession (core/next_step); on
    bool nextStep = true;
    // 3.0.16-beta.8 (the owner: «для магов и пристов показывать количество гемов, а для монков ... сферы»):
    // [interface] hotbar_supplies - what the bar's skills spend (gems, Holy Water, stones, bottles) and the spirit
    // spheres on pills after the ammo's (core/supplies, win/sphere_watch); off
    bool hotbarSupplies = false;
    // 3.0.16-beta.13 (the owner's picks 1, 5, 6, 19, 20 of «20 идей»): [interface] skill_needs (a skill short of its
    // gem or spheres a red plate), combo_window (the Monk's chain gold, Asura ready blue), broken_gear, pet_hunger
    // (win/upkeep_watch); all off
    bool skillNeeds = false, comboWindow = false, brokenGear = false, petHunger = false;
    // 3.0.16-beta.21 (the owner's pick 7 of «20 идей»): ground_timers - the own walls' and traps' time rings on the
    // ground (win/ground_marks); off at first
    bool groundTimers = false;
    // 3.0.11-beta.129 (the owner «делай»): [interface] ammo_sound - a short soft chime when 10 arrows are left and
    // when none are (core/ui_chime, win/ammo_sound through the game's own sound player); on
    bool ammoSound = true;
    // 3.0.18-beta.144 (the owner: element things such as a wind weapon in their own colour): [interface]
    // element_colours - a thing with an element (core/item_elements: the server's table, a forged one's, an armour
    // card's) in its colour - its name in the lists and the tip, a dot in its cell; on
    bool elementColours = true;
    // 3.0.28-beta.31 (the owner 29.12: «делай»): [interface] item_words - the items' descriptions in the interface's
    // language (core/item_words); 0 - the game's English ones; on
    bool itemWords = true;
    // 3.0.11-beta.86 (the concept «Контроллер в интерфейсе uaRO», stage 2): [interface] pad_hints - played with the
    // controller (core/input_mode), its buttons on the interface instead of the keys' names (core/pad_glyphs); on
    bool padHints = true;
    // 3.0.11-beta.87 (stage 3): [interface] target_ring - the pad's target in a gold ring on the ground
    // (win/ground_marks)
    TargetRing targetRing = TargetRing::Pad;
    // 3.0.11-beta.95 (the owner: «Полоски HP мобов - всем показывай»): [interface] mob_hp - HP bars over the monsters'
    // heads from their name lines' per cent (core/mob_hp, win/mob_hp); the target's and the wounded's
    MobHp mobHp = MobHp::All;  // 3.0.11-beta.100 (the owner: «а можно чтобы над мобами всегда хп висело?»)
    // 3.0.11-beta.293 (R-9R6G7A, the owner: «это окошко возле моба не надо»): [interface] mob_hp_percent - the per
    // cent's plate by the target's bar
    bool mobHpPercent = false;
    // 3.0.13-beta.3 (the owner's pick 10 of «50 идей»): [interface] boss_bars - an MVP's bar wider and gold, another
    // boss's wider and violet; off as new looks are
    bool bossBars = false;
    // 3.0.13-beta.13 (the owner's pick 44 of «50 идей»): [interface] who_hits - the monsters hitting the character
    bool whoHits = false;
    // 3.0.20-beta.84 (R-7WTVBF «когда отдаляю, то полоска хп выглядит огромной»): [interface] far_bars - the bars
    // under the characters (the game's) and over the monsters (ours) smaller with the camera further out than the
    // game's own views, as the characters are (core/gauge_scale); on
    bool farBars = true;
    // 3.0.13-beta.7 (the owner's pick 18 of «50 идей»): [interface] quick_teleport - a teleport on the same map without
    // the game's 255 ms of darkening (win/teleport_fade)
    bool quickTeleport = false;
    // 3.0.13-beta.8 (the owner's pick 2 of «50 идей»): [interface] screen_shake - Earthquake and the like shake the
    // camera (the game's); 0 never (win/teleport_fade stillScreen)
    bool screenShake = true;
    // 3.0.13-beta.8 (the owner's pick 23 of «50 идей»): [interface] skill_jokes - Frost Joke and Scream say their line
    // in the chat (the game's); 0 not
    bool skillJokes = true;
    // 3.0.13-beta.9 (the owner's pick 25 of «50 идей»): [interface] swear_filter - the game refuses texts with words of
    // manner.txt (the game's); 0 not
    bool swearFilter = true;
    // 3.0.13-beta.10 (the owner's pick 29 of «50 идей»): [interface] esc_cutin - Esc closes the NPC's picture too
    bool escCutin = true;
    // 3.0.13-beta.11 (pick 42 of «50 идей»): [interface] follow - Shift+click on a player follows it for good
    bool follow = true;
    // 3.0.11-beta.88 (stage 4): [interface] pad_walk - the left stick walks without the mouse, an arrow on the ground
    // (a prototype for the owner: off till checked)
    PadWalk padWalk = PadWalk::Arrow;  // 3.0.11-beta.102: by the map's cells by default (core/stick_walk)
    // 3.0.11-beta.103: [interface] walk_arrow - how the arrow of pad_walk = arrow looks (core/ground_way walkShape)
    WalkLook walkArrow = WalkLook::Chevrons;
    // 3.0.18-beta.125 (the concept «Ігровий інтерфейс»: «Клавіші»): [interface] key_hunt,
    // key_mvp, key_tracker, key_party, key_recap - our windows' Ctrl letters (by closedwin::Own; 0 none), one of
    // closedwin::kFreeLetters
    closedwin::Keys ownKeys = closedwin::kDefaultKeys;
    CursorLook cursorLook = CursorLook::Game;  // 3.0.11-beta.198: [interface] cursor
    // 3.0.28-beta.23: [interface] cursor_now - the cursor drawn where the mouse is as the picture goes to the card
    bool cursorNow = true;
    // 3.0.11-beta.105 (the owner: «а можно клетку куда идти над стрелкой не рисовать?»): [interface] walk_mark - the
    // mark at the arrow's end where the character goes (a diamond, a cell's corners or frame, a small ring)
    bool walkMark = false;
    // 3.0.18-beta.207 (the keyboard concept, stage 1): [interface] arrows_walk - the arrows walk while the chat line is
    // empty (win/key_walk)
    bool arrowsWalk = true;
    // 3.0.18-beta.208 (stage 2): [interface] walk_mode - the walk mode on (` switches it in the game, written here)
    bool walkMode = false;
    // 3.0.24-beta.55 (item 12: the keyboard concept's rebinding): [keys] - the walk mode's keys (core/key_binds)
    keybinds::Binds keys;
    // 3.0.18-beta.209 (stage 3): [interface] space_action - Space with the chat line empty acts (the pad's A);
    // 3.0.26-beta.2: off by default - without the walk mode the keys type in the chat as in the original game (the
    // testers' doc 13.12: a Space on an empty line talked to NPCs); the walk mode's Space is its own ([keys] attack)
    bool spaceAction = false;
    // 3.0.21-beta.13 (the owner: «надо пройтись и в таких моментах наделать подсказки»): [interface] control_hints - a
    // line at the bottom says what to press where the keys or the mouse do something else (core/key_hints); on
    bool keyHints = true;
    // 3.0.11-beta.90 (stage 6): [interface] pad_tiles - Start opens the windows' tile (win/pad_tiles); off: the pad's
    // own menu, as before
    bool padTiles = true;
    // 3.0.11-beta.35: [interface] buffs - stage 7 of the new interface (the HUD, the buffs first; the owner's approved
    // column, the row a choice): the game's own status icons hidden, the driver's under the minimap (core/buff_panel)
    BuffsLook buffs = BuffsLook::Off;
    // 3.0.11-beta.63: [interface] buffs_overflow - the concept's question 17: «ще N» by default (variant 1), a second
    // column a choice (variant 2); the debuffs that do not fit open columns of their own either way
    BuffsOverflow buffsOverflow = BuffsOverflow::More;
    // 3.0.11-beta.36: [interface] character - the character block at the top left (core/char_block), the game's Basic
    // Info window hidden; its compact look bars or rings (the owner: «кольца или полоски на выбор»)
    CharacterLook character = CharacterLook::Off;
    // 3.0.11-beta.38: [interface] target - the target's card at the top middle (core/target_card): the monster the
    // character fights, its element and what hurts it; its card in «Довідник» by a click
    bool targetCard = false;
    // 3.0.11-beta.39: [interface] party - the party's panel at the top left (core/party_panel): each member's HP per
    // cent with its bar, its map when elsewhere
    bool partyPanel = false;
    // 3.0.11-beta.70: [interface] tracker - the concept's «Відстеження» left of the buffs (core/tracker_panel): the
    // quests, the way and the items the player pinned
    bool tracker = false;
    // 3.0.11-beta.40: [interface] hotbar - stage 8 of the new interface: the hotkeys' bar at the bottom middle
    // (core/hotbar_panel), the game's own hidden
    bool hotbar = false;
    // 3.0.11-beta.41: [interface] chat - stage 8: the chat at the bottom left with its tabs (core/chat_panel), the
    // game's own out of sight
    bool chat = false;
    // 3.0.11-beta.42: [interface] items and status - stage 8's windows: «Речі» (core/item_window) and
    // «Характеристики» (core/stat_window) in place of the game's own while they are open
    bool itemsWindow = false, statusWindow = false;
    // 3.0.11-beta.186 (the tester: «тут дублюючий інтерфейс»): [interface] item_toast - «+N …» of a thing picked up
    // over the bag (win/item_window drawToast), the game's own box at the top (its window 0x3A) hidden for it
    bool itemToast = true;
    // 3.0.11-beta.96 (the owner: «доделаем окна интерфейсов»): [interface] skills - «Навички» (core/skill_window) in
    // place of the game's own skill tree while it is open; on with the new minimap
    bool skillsWindow = false;
    // 3.0.11-beta.97: [interface] equip - «Спорядження» (core/equip_window) in place of the game's equipment window
    bool equipWindow = false;  // 3.0.24-beta.148: on with the new interface (config.cpp), as the other windows
    // 3.0.11-beta.98: [interface] npc_talk - the NPC talk (core/npc_talk) in place of the game's text and menu windows
    bool npcWindow = false;
    // 3.0.11-beta.255 (the NPC concept, question 6): [interface] npc_remember - the option chosen last time at the
    // same NPC's menu chosen again when it opens (each character's own, win/npc_talk)
    bool npcRemember = true;
    // 3.0.11-beta.273 (the owner's feature 1): [interface] portraits - the whole character on its character select's
    // place, not its head alone; 3.0.27-beta.77: made of the game's sprites (win/char_figure), no snapshot of the game
    bool portraits = true;
    // 3.0.11-beta.275 (the owner's feature 2): [interface] char_carousel - the character select's places round the
    // chosen one, two neighbours each side (core/char_select carouselLayout)
    bool charCarousel = true;
    // 3.0.11-beta.276 (the owner's feature 7): [interface] delay_ring - the delay after a skill (the server's, cut by
    // DEX) swept over the hotbar's skills (win/skill_delay_watch)
    bool delayRing = true;
    // 3.0.11-beta.277 (the owner's feature 8): [interface] death_recap - the last hits on the death screen
    bool deathRecap = true;
    // 3.0.11-beta.278 (the owner's features 6 and 10): [interface] hunt_panel - «Полювання»: DPS, exp/h, zeny/h, kills
    bool huntPanel = false;
    // 3.0.11-beta.279 (the owner's feature 5): [interface] mob_card - the monster's card by the cursor
    bool mobCard = false;  // 3.0.11-beta.294 (the owner: «выключить по умолчанию, с геймпада это не удобно»)
    // 3.0.11-beta.280 (the owner's feature 9): [interface] mvp_timers - the bosses seen dying and their return
    bool mvpTimers = true;
    // 3.0.11-beta.281 (the owner's feature 16): [interface] potion_warn - the hotbar's healing items running low
    bool potionWarn = true;
    // 3.0.11-beta.282 (the owner's feature 18): [interface] party_alarm - the healer's alarm on the party's panel
    bool partyAlarm = true;
    // 3.0.11-beta.283 (the owner's features 12 and 11): [interface] drop_names - the items on the ground named while
    // Alt is held; [interface] drop_highlight - the valuable ones (cards, gear, dear) always
    bool dropNames = true, dropHighlight = true;
    // 3.0.11-beta.288 (the owner's feature 20): [interface] layout_per_char - each character's own interface layout
    bool layoutPerChar = false;
    // 3.0.11-beta.290 (the owner's feature 22): [interface] homun_ai - our homunculus and mercenary AI written into
    // AI\USER_AI (/hoai, /merai); homun_aggressive, homun_defend, homun_skills - its choices
    bool homunAi = true, homunAggressive = false, homunDefend = true, homunSkills = true;
    // 3.0.11-beta.100: [interface] shop - the NPCs' shops (core/shop_window) in place of the game's deal windows
    bool shopWindow = false;
    // 3.0.11-beta.115: [interface] storage - the Kafra storage (win/storage_window: «Склад», «Речі» beside it) in
    // place of the game's storage window
    bool storageWindow = false;  // 3.0.24-beta.148: on with the new interface (config.cpp)
    // 3.0.11-beta.116: [interface] trade - the trade (win/trade_window: «Обмін», «Речі» beside it) in place of the
    // game's trade window
    bool tradeWindow = false;
    // 3.0.11-beta.140 (the owner «давай»): [interface] menu - the game's menu (Esc) and its death screen
    // (win/menu_window, core/menu_window) in place of the game's windows 0x30, 0x13 and 0x88
    bool menuWindow = false;
    // 3.0.11-beta.149 (the owner: «сделай все без остановки»): [interface] cards - the game's item card and skill card
    // (win/info_card, core/info_card) in place of its windows 0xC and 0x2E
    bool cardWindows = false;
    // 3.0.11-beta.150: [interface] asks - a trade's, a party's, a guild's, a friend's request and an NPC's number or
    // words to type (win/ask_card, core/ask_card) in place of the game's windows 0x20, 0x23, 0x46, 0x6D, 0x38, 0x64
    bool askWindows = false;
    // 3.0.11-beta.151: [interface] messages - the game's message boxes and its waits (win/msg_box) in the new look
    bool messageBoxes = false;
    // 3.0.11-beta.151: [interface] login - the game's login window (win/login_card) in the new look
    bool loginWindow = false;
    // 3.0.11-beta.173: [interface] login_status - the server's status line under the login window (on)
    bool loginStatus = true;
    // 3.0.11-beta.174: [interface] login_news - the site's event or news now above the status line (on)
    bool loginNews = true;
    // 3.0.11-beta.177: [interface] login_view - the login screen's view: «Полиця» (shelf), «Класичний» (classic),
    // «Продовжити» (continue)
    loginview::View loginView = loginview::View::Shelf;
    // 3.0.11-beta.174: [utility] language - the driver's words' language ("uk", "ru", "en"; "" Windows'), at once
    std::string language;
    // 3.0.11-beta.152: [interface] char_select - the game's character select (win/char_select) in the new look
    bool charSelectWindow = false;
    // 3.0.11-beta.153: [interface] char_make - the game's character make (win/char_make) in the new look
    bool charMakeWindow = false;
    // 3.0.11-beta.154: [interface] cart - the merchant's cart (win/cart_window) as «Візок»
    bool cartWindow = false;
    // 3.0.11-beta.155: [interface] counts - the game's «how many» window (win/ask_card) as a count card
    bool countWindow = false;  // 3.0.24-beta.148: on with the new interface (config.cpp)
    // 3.0.11-beta.156: [interface] vending - another's shop (win/vend_shop) as «Лавка»
    bool vendWindow = false;
    // 3.0.11-beta.157: [interface] picks - the magnifier's and a card's choice of things (win/pick_card)
    bool pickWindows = false;
    // 3.0.11-beta.158: [interface] party_setup - the party's settings (Alt+P, win/party_setup) as a card
    bool partySetupWindow = false;
    // 3.0.11-beta.159: [interface] pet - the pet's window (Alt+J, win/pet_card) as a card
    bool petWindow = false;
    // 3.0.11-beta.160: [interface] homun - the homunculus' window (Alt+R, win/homun_card) as a card
    bool homunWindow = false;
    // 3.0.11-beta.161: [interface] merc - the mercenary's window (Ctrl+R, win/merc_card) as a card
    bool mercWindow = false;
    // 3.0.11-beta.162: the game's options window (Alt+O, win/options_card) as a card. 3.0.21-beta.7: it is
    // «Налаштування», the player's place for everything that applies at once - on whatever the interface's look;
    // [interface] settings_window is its switch, a diagnostic (the old line [interface] options is not read: two of the
    // three looks wrote it as 0)
    bool optionsWindow = true;
    // 3.0.11-beta.163: [interface] social - the friends and party window (win/social_card) as a card
    bool socialWindow = false;
    // 3.0.11-beta.164: [interface] servers - the game's server select (win/server_card) as a card
    bool serverWindow = false;
    // 3.0.11-beta.165: [interface] guild - the guild's window (Alt+G, win/guild_card) as a card
    bool guildWindow = false;
    // 3.0.11-beta.166: [interface] my_shop - one's own open shop (win/my_shop) as a card
    bool myShopWindow = false;
    // 3.0.16-beta.33: [interface] vend_setup - opening one's shop (the game's vending windows 0x29 and 0x2A) as one
    // card (win/vend_setup); off at first
    bool vendSetupWindow = false;
    // 3.0.24-beta.23: [interface] sale_chime - «Моя лавка»: a soft chime when a thing sells
    bool saleChime = true;
    // 3.0.11-beta.168: [interface] whisper_setup - the whisper's settings (win/whisper_setup) as a card of switches
    bool whisperSetupWindow = false;
    // 3.0.11-beta.169: [interface] macros - the chat's macros (Alt+M, win/macro_card) as a card
    bool macroWindow = false;
    // 3.0.11-beta.204: [interface] tips - the game's «Tip of the Day» (win/tip_window) as a card
    bool tipWindow = false;
    // 3.0.18-beta.180: [interface] loading_bar - the game's map loading bar (win/loading_bar) in the new look
    bool loadingBar = false;
    // 3.0.11-beta.205: [interface] emotes - the game's emotion list (Alt+L, win/emote_window) as a card
    bool emoteWindow = false;
    // 3.0.11-beta.206: [interface] commands - the game's command list (Alt+Y, win/command_window) as a card
    bool commandWindow = false;
    // 3.0.11-beta.207: [interface] chat_rooms - the game's chat room windows (Alt+C, win/chatroom_window) as cards
    bool chatRoomWindows = false;
    // 3.0.11-beta.209: [interface] detail_console - Alt+D opens the driver's console in place of the game's «Arrange
    // Detail» window (win/detail_window)
    bool detailConsole = false;
    // 3.0.11-beta.211: [interface] popups - the game's popup menus (win/popup_window) as cards
    bool popupMenus = false;
    // 3.0.11-beta.212: [interface] whispers - the game's 1:1 whisper windows (win/whisper_window) as cards
    bool whisperWindows = false;
    // 3.0.11-beta.142 (the owner's concept «маг, прист и хант на геймпаде», answer 9 «дать»): [interface] skill_cells -
    // a ground skill's cells, as the server makes them (core/skill_area), shown on the ground after a cast by the pad
    // or the mouse (win/ground_marks); 0: none
    bool skillCells = true;
    // 3.0.16-beta.7 (the owner: «делай все» - ground cells): [interface] mouse_cell - the game's cell under the mouse
    // (grid.tga, uaRO.exe 0x4FAB0E) drawn anew as a ground skill's cell is (win/ground_marks); off: the game's own
    bool mouseCell = false;
    // 3.0.25-beta.3 (Reddit 9.12, a player: «convey the areas you cannot walk better than the original game»; the owner
    // «бери все»): [interface] wall_cell - a red cell under the mouse where the character cannot walk (walls, deep water,
    // cliffs - the .gat's types 1 and 5: the game draws no cell there), while a click there would walk (the game's
    // arrow; win/ground_marks); off: none, as the game
    bool wallCell = false;
    // 3.0.25-beta.21 (RO Classic+'s «no loading screens», the owner's pick 10.12 - each its own switch): [interface]
    // seamless_maps - a map changed from the world keeps the world's last picture on the screen while the next map
    // loads, the game's loading picture past 2.5 s and on the first map (core/seamless_map); off: the game's own
    bool seamlessMaps = false;
    // 3.0.25-beta.22 (RO Classic+ 4 and 3 - the owner 10.12 «1, 3,4,5,6,7,8,9», «нужно сделать так чтобы эту функцию
    // можно было включать и выключать»): [interface] kill_counts - each character's kills of each monster for all time
    // (uaro-graphics\kills.txt), after the level on the target's card; [interface] collection - «Колекція» (Ctrl+L):
    // the cards and pets the account ever held (uaro-graphics\collection.txt) and the kills (core/collection_book)
    bool killCounts = false;
    bool collection = false;
    // 3.0.27-beta.92 (the owner 27.12, R-ANHT38): [interface] quests - «Квесты» (Ctrl+U): where the character is in the
    // quests the site follows (core/quest_log)
    bool quests = true;
    // 3.0.25-beta.23 (RO Classic+ 7 - the owner 10.12 «1, 3,4,5,6,7,8,9», «нужно сделать так чтобы эту функцию
    // можно было включать и выключать»): the chances as the server counts them (core/chances) - [interface]
    // refine_chance: the blacksmith's in the things' tips and the equipment's slots; taming_chance: taming on the
    // target's card; pharmacy_chance: Pharmacy's in the making list of our choice card
    bool refineChance = false;
    bool tamingChance = false;
    bool pharmacyChance = false;
    // 3.0.27-beta.13 (RO Classic+ idea 18: «сравнение вещи с надетой в подсказке: что прибавится, что убавится»):
    // [interface] gear_bonuses - the bag's gear tip tells what its bonuses and its cards' give against the worn one's
    // (core/gear_compare bonusLines): the better in one line, the worse in another
    bool gearBonuses = false;
    // 3.0.25-beta.24 (RO Classic+ 5 and 6 of the owner's pick 10.12, each its own switch): [interface] smart_cast - a
    // skill's key casts at once on what is under the cursor, the party panel's rows too (win/smart_cast); nothing fit
    // there or Ctrl held: the game's aim. [interface] party_buffs - the party panel's buffs (PartyBuffs)
    bool smartCast = false;
    PartyBuffs partyBuffs = PartyBuffs::All;
    // 3.0.27-beta.10 (#291, RO Classic+'s «which monster comes next» and heal key; the owner 16.12 «можно»,
    // «приступай»; each its own switch, off): [interface] target_skip_taken, target_skip_plants, target_bosses_first -
    // Tab's and the auto-target's rules (the pad's, the walk mode's, the 3D view's: pad/core/logic/targeting);
    // heal_lowest - Heal and Potion Pitcher on the party's most hurt in reach (core/heal_pick: win/smart_cast and the
    // pad's controller)
    bool targetSkipTaken = false, targetSkipPlants = false, targetBossesFirst = false, healLowest = false;
    // 3.0.27-beta.11 (RO Classic+ idea 10): [interface] target_skip_passive - Tab and the auto-target leave out the
    // monsters that do not attack first; [interface] target_after_kill - the target killed: the nearest free one
    bool targetSkipPassive = false, targetAfterKill = false;
    // 3.0.27-beta.12 (RO Classic+ idea 8, core/head_bars): [interface] head_bar_self, head_bars_party - HP bars over
    // the heads instead of the game's under the feet (yours with SP); head_bar_numbers, head_bar_ticks,
    // head_bar_hide_full - the numbers on them, a tick each 10 %, none at full HP
    bool headBarSelf = false, headBarsParty = false, headBarNumbers = false, headBarTicks = false,
         headBarHideFull = false;
    // 3.0.27-beta.12 (RO Classic+ idea 17, core/target_card): [interface] target_of_target - the target's card says
    // whom its monster hits; [interface] boss_frame - an MVP's or a boss's card framed, its distance in cells, a boss
    // in sight shown with no target
    bool targetOfTarget = false, bossFrame = false;
    // 3.0.27-beta.12 (RO Classic+ idea 15, core/damage_numbers, win/damage_numbers): the game's own damage digits -
    // [interface] short_numbers (12K for 12345, a K in the digits' style), miss_hidden (the game's own /miss),
    // number_opacity (30-100 %, every number's frame), number_motion (game, up, side, scatter); the game's by default
    bool shortNumbers = false, missHidden = false;
    // 3.0.27-beta.13 (RO Classic+ idea 16): a party member's own frame anywhere on the screen - a right click on its
    // row in the party's panel puts it out (core/party_frames, win/party_frames)
    bool partyFrames = false;
    int numberOpacity = 100;
    NumberMotion numberMotion = NumberMotion::Game;
    // 3.0.27-beta.10 (#292, RO Classic+'s party pings): [interface] party_marks - the middle button sends the party a
    // mark as a party chat line, ours drawn on the ground and the minimap (core/party_marks, win/party_marks); off
    bool partyMarks = false;
    // 3.0.27-beta.11 (RO Classic+ idea 9): [interface] names_monsters / names_npcs / names_players / names_pets - every
    // actor's name on the screen, a monster's with its level and HP % (core/actor_names, win/actor_names); each off
    bool namesMonsters = false, namesNpcs = false, namesPlayers = false, namesPets = false;
    // 3.0.27-beta.11 (RO Classic+ idea 14): [interface] corner_clock - a clock under the minimap's round trip; a click
    // on it shows the server's time (Kyiv's) and back; off
    bool cornerClock = false;
    // 3.0.27-beta.11 (RO Classic+ idea 20, «Где вас видит сервер»): [interface] server_position - the cell the server
    // has the character in marked on the ground when the screen's character stands a cell or more away; off
    bool serverPosition = false;
    // 3.0.16-beta.7 (the owner: «делай все» - shop signs, chat bubbles): [interface] signs - the shops' and the chat
    // rooms' signs over the characters (the game's world windows 0x69673C, 0x6966A4) as the new look's plates
    // (win/world_signs); off: the game's own
    bool worldSigns = false;
    // 3.0.11-beta.143: [interface] ground_counts - on a ground skill's hotbar slot its walls standing («2/3»: Fire
    // Wall, Quagmire, Fire Pillar - core/ground_units) or a trap's Traps in the bag («×37»), its edge flashing amber
    // when a wall burnt out; 0: none
    bool groundCounts = true;
    // 3.0.11-beta.46: [interface] animations - the new interface's motion (core/ui_motion): the target's card, the
    // character block's views, a new level's flare, the low HP warning sliding in; 0: all at once
    bool animations = true;
    // 3.0.11-beta.47: [interface] panel_opacity and window_opacity - the new interface's grounds (core/ui_style): the
    // HUD's panels 50-100 % (80), the windows 80-100 % (90)
    // 3.0.24-beta.46 (the audit 28.11, the owner's «да»): the windows opaque - at 90 the windows under them, the menu
    // and the players' names read through (settings::windowsOpaqueOnce moves an old 90 over once)
    int hudOpacity = 80, windowOpacity = 100;
    // 3.0.11-beta.48: [interface] cast - the character's cast over the hero in the new look (core/cast_bar), the
    // game's own gauge hidden while it shows
    bool castLabel = false;
    // 3.0.27-beta.9 (#293, RO Classic+'s cast bars for all): [interface] monster_casts - the monsters' and the bosses'
    // casts over them as the hero's (core/mob_casts, win/mob_casts); off till seen in the game
    bool monsterCasts = false;
    // 3.0.11-beta.50: [interface] low_hp_edge 0-100 - the screen's edges red at low HP, its strength (0: none)
    int lowHpEdge = 0;
    // 3.0.18-beta.7: [interface] uaui - the RmlUi spike (Claude Doc «Концепция: единая библиотека интерфейса»); since
    // 3.0.18-beta.11 the new interface's parts moved to uaUI drawn by it (win/uaui), its cost in the log; off unless
    // asked for; 3.0.18-beta.68 (the owner's stage 6: «сделай 1,2,3,4,5,6») on by default
    bool uaui = true;
    // 3.0.18-beta.11: [interface] uaui_showcase - uaUI's components in one window, for the developers (with uaui on)
    bool uauiShowcase = false;
    // 3.0.18-beta.61: [interface] uaui_effects (uaUI)
    bool uauiEffects = false;
    // 3.0.18-beta.58: [interface] uaui_motion (uaUI)
    bool uauiMotion = false;
    // 3.0.18-beta.13: [interface] theme - uaUI's parts' colours and corners (core/ui_theme), the palette's file
    // (uaro-graphics\ui\palette.txt) over it; 3.0.24-beta.19 (docs/superpowers/specs/2026-11-27-item-windows-redesign-design.md):
    // dark | light (the old standard, classic, contrast: dark); [interface] theme_hud, theme_chat, theme_items,
    // theme_trade, theme_windows, theme_settings = same | dark | light (uitheme::Group's order); [interface] accent =
    // auto | gold | blue | green | red | own, accent_colour = #RRGGBB (own's; written by the palette, no row)
    std::string uiTheme = "dark";
    std::array<std::string, uitheme::kGroups> uiGroups{"same", "same", "same", "same", "same", "same"};
    std::string uiAccent = "auto";
    std::string uiAccentColour;
    // 3.0.27-beta.14 (RO Classic+ idea 13: «свои цвета темы: больше десятка (фоны, рамки, текст, ячейки, подсказки,
    // полоски); сохранить тему и передать файлом»): [interface] own_colours - the colours by their roles over the
    // theme (core/theme_colours); colour_<role> = #RRGGBB | auto each (Alt+O's palette writes them, no row each);
    // colour_role - the role that palette paints; theme_file - the theme's file last saved or taken there
    // (uaro-graphics\ui\themes)
    bool ownColours = false;
    themecolours::Own uiColours{};
    std::string colourRole = "ground";
    std::string themeFile;
    // 3.0.11-beta.54: [interface] size - the new interface's size against the concept's: 0 auto (smaller on a small
    // game, core/ui_style autoSize), else 50-150 per cent
    int uiSize = 0;
    // 3.0.11-beta.67: [interface] text_size - the concept's «Масштаб текста 80–150 %»: the windows one reads in (the
    // chat, «Довідник», «Речі», «Характеристики») larger or smaller as a whole, per cent of [interface] size's
    int textSize = 100;
    // 3.0.15-beta.9 (a player: «а можно якось зробити щоб окна складу і ГІ складу зменшити»): [interface]
    // item_windows - «Речі», the storage (the guild's too) and the cart smaller, per cent of the reading windows' size
    int itemWindows = 100;
    // 3.0.11-beta.7: [interface] reference - «Довідник» (win/reference_window): Ctrl+F in the game
    bool referenceWindow = true;  // 3.0.11 (the owner: the new interface for all) - «Довідник» with it
    // 3.0.24-beta.2 ([interface] settings_full): Alt+O opens on every area and group, not on the simple page
    bool settingsFull = false;
    PanelLayout panelLayout = PanelLayout::Row;
    int panelSize = 100, panelOpacity = 90;
    std::string panelPlace;
    NotifySettings notify;      // 3.0.4-beta.3
    // 3.0.4-beta.5, [camera] indoor: building maps (data\indoorrswtable.txt) - the camera turns, tilts and zooms out
    // as outdoors (win/game_camera keepCameraFree)
    bool cameraIndoor = true;
    // 3.0.4-beta.17, [camera] zoom_limit: the camera out no further than the character stays this side of the game's
    // far plane (win/game_camera limitZoom, camera::kZoomLimit; R-35N5QN)
    bool cameraZoomLimit = true;
    // 3.0.11-beta.184, [camera] remember: the camera's zoom and tilt as the player left them, outdoors and in buildings
    // apart, kept between the games in uaro-graphics\camera.txt (win/game_camera rememberCamera; R-ANMTEJ)
    bool cameraRemember = true;
    // 3.0.13-beta.5 (the owner's pick 15 of «50 идей»): [camera] tilt - game, lower or ground (core/game_camera
    // tiltRoom)
    std::string cameraTilt = "game";
    // 3.0.27-beta.11 (RO Classic+ idea 19, «плавная камера»): [camera] smooth - the turn, the tilt and the zoom glide
    // softer, the same at any frame rate (core/smooth_camera, win/smooth_camera); off: the game's tenth a frame
    bool cameraSmooth = false;
    // 3.0.19-beta.10: [view3d] the 3D view (Ctrl+Shift+V, core/view3d): the field of view from the eyes and from
    // behind (degrees), the mouse's speed (percent of 0.07 degrees a count)
    int view3dFovFirst = 70, view3dFovBehind = 60, view3dMouse = 100;
    int view3dDistance = 1200;  // 3.0.19-beta.24: the 3D view's sight (core view3d::kSightDefault), 800-1500
    bool view3dThreat = true;   // 3.0.19-beta.36: [view3d] threat - the threat's arc (core/threat_arc)
    // 3.0.19-beta.36 (the owner: «автонаводка на мобов раздражает, можно без нее?»): [view3d] aim_pull - the
    // crosshair pulled onto a monster near it and the one Tab locked; off: the monster right under it alone
    bool view3dAimPull = false;
    // 3.0.24-beta.116 (the 3D combat concept: «уголки или кольцо… выбор в настройках»): [view3d] crosshair - the 3D
    // view's crosshair in the game's cursors' style, four corners or a round ring about the game's dot
    CrosshairStyle view3dCrosshair = CrosshairStyle::Corners;
    // 3.0.24-beta.118 (the 3D combat concept, piles «как справа»): [view3d] fan - monsters in one cell drawn apart
    bool view3dFan = true;
    // 3.0.19-beta.39: [view3d] face - standing, the character turned where the camera looks (core view3d::faceToward)
    bool view3dFace = true;
    // 3.0.19-beta.54 (the owner: «может персонажа по центру поставить в 3д?»): [view3d] shoulder - behind, the camera
    // to the right of the head as before (the crosshair free); off: the character in the middle (core view3d::place)
    bool view3dShoulder = false;
    // 3.0.20-beta.4 (stage 2b of «Модели нашим рендером»): [view3d] own_models - in the 3D view the game's still models
    // drawn by the renderer as captured (core/game_models), the game's own draw of them left out; 3.0.20-beta.9 from
    // above too, 3.0.20-beta.14 the moving ones; 3.0.20-beta.15 (the owner's «делай все», stage 5): on by default
    bool view3dOwnModels = true;
    // 3.0.19-beta.42: [view3d] fast_ground - the game's far ground cells worked out one frame in 8 while the renderer's
    // own ground is drawn in their place (core/ground_thin)
    bool view3dFastGround = true;
    // 3.0.22-beta.24 (the owner 19.11 «делай 1-4», 1 - the cinema camera): [view3d] free_speed - the free camera's and
    // its flight's speed, percent of the usual; free_smooth - it gathers speed and comes to rest gently, the mouse's
    // turn eased (core view3d::glideStep, easeLook); off: at once as before
    int view3dFreeSpeed = 100;
    bool view3dFreeSmooth = true;
    // 3.0.24-beta.127 (the owner's swings measured: the mouse's moves come unevenly into the frames - the picture's
    // step 41, 105, 43 px): [view3d] mouse_smooth - the view behind and from the eyes follows the mouse's turn over
    // some 16 ms (core view3d::followLook), a frame's double step shared with the next; off: each frame's own as before
    bool view3dMouseSmooth = true;
    bool buffTimers = true;  // 3.0.4-beta.6, [buffs] timers: the time left on the buff icons (win/buff_overlay)
    bool buffEaten = true;   // 3.0.29-beta.1, [buffs] eaten: the food without an icon of the game's in the column
    bool clientUpdates = true;  // 3.0.2-beta.5: [client] updates - the GRFs in updates\ over the game's archives
    // 2.12: [renderer] safe_mode - Direct3D 11 without the risky parts (core/safe_mode), asked by the player
    bool safeMode = false;
    // 2.15: [utility] mode = developer - the settings app's Developer mode: uaRO Studio's keys work in the game
    bool developer = false;
    bool bridgeDpiScale = true;
    // Part 4 (test): [renderer] remix = 1 draws through Direct3D 9's fixed function, with the world in world space:
    // RTX Remix when its d3d9.dll is next to uaRO.exe, else the system's Direct3D 9.
    bool remix = false;
    DisplayMode mode = DisplayMode::Auto;
    int monitor = 0;       // 0 = the main monitor
    int windowWidth = 0;   // window mode: inner size in pixels; 0 = the size the game asks for
    int windowHeight = 0;
    bool highResolution = true;  // draw at the window's real pixels under Windows scaling (stage 3); false = 0.2
    UiFilter uiFilter = UiFilter::Sharp;
    bool crispText = true;       // window text and lines at the window's real pixels when k > 1 (stage 6)
    // 3.0.18-beta.178: the damage digits, Miss, Guard, Critical!!, Lucky and the crits' stars from sharp copies of
    // the game's own frames (core/sharp_frames.hpp) - as the game has them, xBR four times larger
    bool crispNumbers = true;
    NumberStyle numberStyle = NumberStyle::Game;  // 3.0.25-beta.25: the digits' look (as the game at first)
    WindowArt windowArt = WindowArt::Xbr;  // 0.41
    // 3.0.22-beta.6 (idea 10; the 3.0.11-beta.292 trial back, removed in 3.0.21-beta.16): [display] dpi_aware - the
    // game's window made per-monitor DPI aware at its creation (the game's thread stays unaware), so that it covers its
    // monitor pixel for pixel (R-PSFZ8K: 3839x2159 at 175 %, composed by DWM - the 72/48 judder). After a restart.
    DpiAware dpiAware = DpiAware::Auto;
    int renderScale = 100;       // %, 100-200: the frame is drawn this much larger and shrunk when shown
    int sharpen = 50;            // 0-100: contrast adaptive sharpening of the picture on screen; 0 = off
    int msaa = 4;                // stage 4: samples per pixel at polygon edges - 0 (off), 2, 4 or 8
    bool alphaToCoverage = true; // stage 4, with MSAA: soft edges where alpha testing cuts textures (leaves, fences)
    int anisotropy = 16;         // stage 4: anisotropic filtering of the world's textures - 0 (off), 2, 4, 8 or 16
    AiSettings ai;
    // 2.2.1: [ai] as the file has it now - ai stays as the game started (the networks and the pack start with it);
    // what is shown follows this one at once (aiKindsShown): a kind off is hidden in a running game
    AiSettings aiNow;
    // 3.0.27-beta.73 (F178): the whole file as the running game read it last (core/live_config) - what the settings'
    // windows show and change: a key read at the game's start alone (dlss, the sound's) stays above as at this start.
    // Null: not read since
    std::shared_ptr<const Config> written;
    EffectSettings effects;
    ConnectionSettings connection;  // 2.6.17
    // Part 3: [quality] dlss = off, dlaa, quality, balanced, performance, ultra or (2.4.2) custom - NVIDIA DLSS in the
    // 64-bit renderer (it starts that renderer; MSAA is off then).
    std::string dlss = "off";
    // 2.4.2: dlss = custom - DLSS at the player's own size (core/dlss_size.hpp): dlss_scale % of the screen (33-100),
    // or dlss_width x dlss_height when written (0 = by the share; one of them alone: the screen's proportions);
    // dlss_model - its network: auto (NVIDIA's for the mode), k, j, l or m (Streamline's presets), any mode.
    int dlssScale = 75;
    int dlssWidth = 0;
    int dlssHeight = 0;
    std::string dlssModel = "auto";
    // 3.0.27-beta.95 (F174, the owner 27.12): [quality] dlss_wait - the first map waits for DLSS's start (seconds in
    // NVIDIA's driver); off: the map at once, DLSS a few seconds after it (core/late_start)
    bool dlssWait = false;
    // 0.75: [quality] taa - the renderer's own temporal anti-aliasing (Direct3D 12, any card; DLSS goes first)
    bool taa = false;
    // Test switches (not on a page): dlss_jitter, dlss_motion = normal or inverted - the sign conventions DLSS
    // expects, should the picture come out blurred (jitter) or smeared (motion).
    bool dlssJitterInverted = false;
    bool dlssMotionInverted = false;
    bool vsync = true;
    // 0 = no limit; 0.85: 60 by default (was none: 150 frames of a game that looks the same at 60)
    int fpsLimit = 60;
    bool savePower = true;  // 0.85: [frames] save_power - 15 frames a second in the background, 30 with no map
    // 2.5.20: [frames] battery_saver - while a laptop runs on its battery: battery_fps frames at most, the effects at
    // most the weak set's, the world at 75 % (core/light_mode.hpp)
    bool batterySaver = false;
    int batteryFps = 30;
    // 0.76: [frames] keep_fps - below this for ten seconds, the costliest effect goes off for the rest of the game
    // (core/effect_costs.hpp); 0 = never
    int keepFps = 0;
    // 3.0.23-beta.2 (the owner: «чтобы не выключали эффекты, пускай фпс просаживается но графика будет»): [frames]
    // keep_effects - nothing goes off for the frames: keep_fps, «Авто»'s own lowering, the light skills stand still
    bool keepEffects = false;
    // 3.0.28-beta.1 (core/small_world): [frames] keep_world - keep_fps with no effect left to turn off draws the world
    // at 75 %, then 50 % for the rest of the game
    bool keepWorld = true;
    // 3.0.28-beta.5 (core/smooth_camera): [camera] even - the camera follows its character by the time, not by the
    // game's steps of 16 ms
    bool cameraEven = true;
    // 3.0.28-beta.3 (the look at the top view 27.12): [frames] by_screen - as many frames as the monitor shows while
    // the card has room (core/screen_rate); [quality] finer - its idle time for a finer picture (core/finer)
    bool framesByScreen = false;
    bool finer = false;
    // 3.0.18-beta.186 (the owner: «делай 2 без остановки»): [frames] light_skills - the game's own light skill effects
    // (its /mineffect's) while the frames run short of keep_fps in a crowd of skills (core/light_skills)
    bool lightSkills = true;
    bool fpsCounter = false;
    // 2.5.16: [quality] world_scale - Direct3D 11: the world drawn at this share (50-100 %) of the picture's size and
    // made larger with sharpening before the interface, which stays sharp (an HD 6570: the world was the frame)
    int worldScale = 100;
    // 2.5.18: [quality] full_colour - the textures in their pictures' own colours, not the 16-bit ones the game makes
    // (core/full_colour.hpp)
    bool fullColour = true;
    // 3.0.19-beta.50: [quality] batch_ground - the game's ground cells in a row with the same textures and states drawn
    // as one (win/dx7 Device7, core/quad_batch); 0: a draw each, as the game gives them
    bool batchGround = true;
    // 2.5.20: [quality] super_light - the weakest cards' mode (core/light_mode.hpp): no effect, no AI picture, the
    // world at half size (3.0.27-beta.72: with Direct3D 12 too, the characters whole), with Direct3D 11 its textures as
    // their colour alone, 16-bit; in a running game and given back when it ends
    bool superLight = false;
    // 3.0.27-beta.95 (F175, the owner 27.12): [view3d] near_maps_light - the neighbouring maps in the 3D view in the
    // super-light mode too; off: they cost a weak computer 1.2 ms of its card and 2-7 of its processor a frame
    bool nearMapsLight = false;
    // 0.62: [display] ui_native - with render_scale over 100 % on Direct3D 12 (no DLSS): the world drawn larger and
    // made smaller, the interface drawn at the screen's own pixels (not drawn larger and made smaller with it)
    bool uiNative = false;
    // 0.65: [display] hdr - Direct3D 12 on a monitor with Windows' HDR on: an HDR10 picture, the brightest a little
    // over white
    bool hdr = false;  // 0.54: [frames] fps_counter - the frame counter at the start (win/fps_overlay.hpp)
    // 3.0.26-beta.20 (R-WCCPRM: Magnum Break's rays white with HDR on): [display] hdr_highlights - how much brighter
    // than white the brightest places go in HDR (the fires, the sparks, the skills' flashes), in % of the most
    // (twice white); 100 = as before, 0 = none brighter than white
    int hdrHighlights = 100;
    int frameGeneration = 0;  // part 3: [frames] frame_generation = off, 2x, 3x, 4x - DLSS frame generation (DLSS on)
    // 2.5.26: [frames] reflex - NVIDIA Reflex with DLSS (the 64-bit renderer): each frame held back until the card is
    // about to be free and the game's next one started only then, so that it takes the mouse late; frame generation
    // turns it on anyway
    bool reflex = true;
    // 3.0.28-beta.18 (core/reflex_pace): [frames] reflex_yield - with Reflex the game does not wait for each frame
    // to be shown where the frames asked for are not reached
    bool reflexYield = true;
    // 3.0.28-beta.21 (core/ground_cell): [frames] fast_cells - the game's ground cells worked out by ours
    bool fastCells = true;
    // 3.0.28-beta.23: [frames] third_list - Direct3D 12 begins a frame without a wait for the drawing of the one
    // before: three lists at the card for two; .24: on, where the card has time left (core/third_list)
    bool thirdList = true;
    bool allowTearing = false;  // let G-SYNC / FreeSync monitors show frames as soon as they are ready
    LogLevel logLevel = LogLevel::Info;
    bool profile = false;  // 0.87: [debug] profile - where the game's thread spends its time, into the log
    // 2.3: [debug] xray - uaRO Studio's X-ray (Ctrl+Shift+F9 too): the textures tinted by how they are shown
    bool xray = false;
    // 2.7.8: [debug] seams_view - the ground seams' strips coloured (1) or coloured over everything (2): what blinks
    // on the hills; 0 the picture as usual
    int seamsView = 0;
    // 3.0.4-beta.35: [debug] weak_card - the card taken as weak by its memory, to try the judge of its speed
    // (core/card_speed.hpp) on a strong one
    bool weakCard = false;
    // 0.88: [debug] state_cache - Direct3D 11 calls only for what changed between the game's draws; 0 calls everything
    // each draw as before (should a picture come out wrong with it)
    bool stateCache = true;
    // 0.89: [debug] fast_pick - the cell under the mouse found along the mouse's ray (win/pick_hook.hpp); 0 leaves the
    // game's own, which tests every cell of the map's pieces the ray passes over
    bool fastPick = true;
    bool fastFtol = true;  // 2.5.20: [debug] fast_ftol - the game's __ftol by fisttp (win/ftol_patch.hpp)
    bool textSizes = true;  // 3.0.28-beta.37: [debug] text_sizes - the game's words measured once (win/text_sizes_hook)
    bool fastTextures = true;  // 2.5.20: [debug] fast_textures - CTexture::Update's rows by SSE2 (texture_hook)
    // 3.0.11-beta.128 (the network plan's step 5): [debug] quick_acks - the game's socket acknowledges each of the
    // server's packets at once (SIO_TCP_SET_ACK_FREQUENCY 1, win/net_watch); off: Windows' delayed ACKs (2)
    bool quickAcks = true;
    // 3.0.24-beta.139 (the owner 5.12 «делай» on «своя метка клиента для сервера»): [debug] login_mark - the game's map
    // login carries uaRO Graphics' mark and the interface's language (core/login_mark), where the server reads nothing
    bool loginMark = true;
    // 3.0.22-beta.32 (the owner 20.11: «пускай будет мсп у всех»): [mcp] enabled - the MCP server for an AI helper
    // (core/mcp, win/mcp_server) on 127.0.0.1 alone, off; port - its port
    bool mcpEnabled = false;
    int mcpPort = 8770;
    // 0.90: [debug] merge_draws - Direct3D 11 sends the game's draws that follow one another with the same state as
    // one draw call (core/draw_batch.hpp); 0 sends each by itself as before
    bool mergeDraws = true;
    // 2.5.16: [debug] shader_variants - Direct3D 11 draws each state of the game's draws with a shader made for it
    // (core/shader_variants.hpp); 0 draws all with the one shader for every state, as before
    bool shaderVariants = true;
    // 3.0.17-beta.7: [debug] record_scene - the driver's messages to the renderer recorded (core/scene_record.hpp)
    bool recordScene = false;
    // 3.0.28-beta.39: [debug] record_effects - the skills' effects' first frames into uaro-effects.txt. It was every
    // beta's: the file written among the game's draws, 4-6 frames of 40-57 ms at the first cast of each skill
    bool recordEffects = false;
    SoundSettings sound;  // 0.91
};

Config parseConfig(const std::string& text);
// 3.0.24-beta.19: the interface's look ([interface] theme, theme_*, accent, accent_colour) for core/ui_theme
uitheme::Look lookOf(const Config& c);
// "interface.theme_hud"... for a group (uitheme::Group's order)
const char* themeGroupKey(uitheme::Group g);
// 3.0.22-beta.25 (the owner 19.11: «когда нажимаю паузу ... надо переводить полностью в режим старого клиента, с
// интерфейсом итд»): the old client's interface - every part of the driver's off (the new windows, the bars, the
// minimap, the cursor, the cell, the hints, the walk by keys, the camera's freedoms), so the game's own windows come
// back; the game's own ways it only lets be switched (the screen's shake, the jokes, the swear filter) as they are,
// and every other setting as it is (the screen, the renderer, the effects - Pause turns those off itself)
Config classicLook(Config c);
// 2.2.1: the kinds of AI pictures shown (bits as ai::Kind: 0 ground, 1 objects, 2 sprites, 3 effects, 4 icons); 0 none
uint8_t aiKindsShown(const AiSettings& a);
// 2.2.2: the sprites' kinds shown, a bit each by sprite_exe::Source (1 monsters, 2 players, 3 NPCs, 4 items); 0 none
uint8_t aiSpritesShown(const AiSettings& a);
// 2.2.2: whether a cell of the game's sprite cache holding `source` (sprite_exe::Source) is drawn from its AI copy -
// monsters, players, NPCs and items by their own bits (`sprites`, aiSpritesShown), an effect's frame by the effects'
// and the cursor by the icons' (`kinds`, aiKindsShown), a frame of no known file while any sprite kind is shown.
bool aiCellShown(uint8_t source, uint8_t kinds, uint8_t sprites);
// 2.2.1 (the console's ↻), 2.2.2 in the core: whether an [ai] kind's switch ("ai.ground", "ai.monsters"...) changed
// from `started` (the game's start) to `now` waits for the next start - a kind turned on that the game started
// without (its pictures were never read). Every other change of a kind shows at once (2.2.2: a kind of sprites alone
// too - the cells of the sprite cache that hold it).
bool aiWaits(const std::string& key, const AiSettings& started, const AiSettings& now);
const char* apiToken(Api a);
const char* displayModeToken(DisplayMode m);
const char* uiFilterToken(UiFilter f);
const char* windowKeysToken(WindowKeys k);  // 3.0.3-beta.6
const char* wayOnGroundToken(WayOnGround w);  // 3.0.11-beta.33
const char* mapStyleToken(MapStyle m);         // 3.0.11-beta.120
const char* chatLookToken(ChatLook l);         // 3.0.26-beta.5
const char* targetRingToken(TargetRing r);    // 3.0.11-beta.87
const char* mobHpToken(MobHp m);              // 3.0.11-beta.95
const char* partyBuffsToken(PartyBuffs b);    // 3.0.25-beta.24
const char* numberStyleToken(NumberStyle s);  // 3.0.25-beta.25
const char* numberMotionToken(NumberMotion m);  // 3.0.27-beta.12
const char* crosshairToken(CrosshairStyle s);  // 3.0.24-beta.116
const char* padWalkToken(PadWalk w);          // 3.0.11-beta.88
const char* walkLookToken(WalkLook w);        // 3.0.11-beta.103
const char* cursorLookToken(CursorLook l);    // 3.0.11-beta.198
const char* buffsLookToken(BuffsLook b);       // 3.0.11-beta.35
const char* buffsOverflowToken(BuffsOverflow b);  // 3.0.11-beta.63
const char* characterLookToken(CharacterLook c);  // 3.0.11-beta.36
const char* panelLayoutToken(PanelLayout l);  // 3.0.3-beta.7
const char* windowArtToken(WindowArt a);
const char* dpiAwareToken(DpiAware a);  // "0", "1", "auto"

}  // namespace uagfx
