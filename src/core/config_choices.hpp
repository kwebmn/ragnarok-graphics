#pragma once
#include <cstdint>

namespace uagfx {

// 3.0.29-beta.60 (the code audit's task 17): the settings' choices and the names of their structs - what a header
// needs that only hands the settings on. The settings themselves are core/config.hpp's: a new one there rebuilt 755
// of the 1844 sources, most of them for one of these words.
struct Config;
struct AiSettings;
struct EffectSettings;
struct SoundSettings;
struct NotifySettings;
struct ConnectionSettings;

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
// 3.0.29-beta.62 (the owner 31.12 «сделать эту полоску более красивее но под стиль старой»): [interface] hp_bars - the
// HP bars under the characters as the game draws them, its colours drawn clean, in a gold frame, two smooth strips
// (core/hp_bar)
enum class HpBars : uint8_t { Game, Clean, Gold, Smooth };
// 3.0.24-beta.116 (the 3D combat concept, the owner: «уголки или кольцо… выбор в настройках»): [view3d] crosshair
enum class CrosshairStyle : uint8_t { Corners, Ring };
// 3.0.11-beta.88 (stage 4): how the controller's left stick walks - holding the game's cursor out (as before), or the
// pad asking for the cell itself with an arrow on the ground
enum class PadWalk : uint8_t { Mouse, Arrow };
// 3.0.11-beta.103 (the owner: «можешь сделать настройку, чтобы можно было выбрать эту стрелку в конфигураторе»):
// [interface] walk_arrow - the look of the stick's arrow on the ground, the variants of the doc «Стрелка хода с
// контроллера - варианты»: chevrons (its advice, B), a slim tapered arrow (A), beta.102's arrow of the concept, a ring
// round the feet with a pointer (C), dots of the way (D), the cell alone (E), none
enum class WalkLook : uint8_t { Chevrons, Slim, Concept, Ring, Dots, Cell, Off };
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
// 3.0.29-beta.90: [interface] circle_look - the character's circle, the block folded (core/circle_sheet): the plain
// rings as before, its HP a liquid in a ball of glass with the SP round it, the two as arcs in a gold rim, the two as
// tubes one in the other; circle_inside - who looks out of it: the character as it is now, its class' portrait
enum class CircleLook : uint8_t { Plain, Orb, Arcs, Glass };
enum class CircleInside : uint8_t { Hero, Art };
// [display] window_art (0.41): how crisp text enlarges the windows' buttons, frames and labels - xBR (core/xbr.hpp),
// the AI (with [ai] ui_pieces) or as the game's pixels.
enum class WindowArt { Xbr, Ai, Pixels };
// 3.0.22-beta.6 (idea 10, core/dpi_aware): the game's window per-monitor DPI aware - where Windows' scaling leaves it
// short of the monitor in full screen (auto), always, never
enum class DpiAware : uint8_t { Auto, On, Off };

// The page's sets: Recommended (the defaults: ground and objects), All (every kind), Custom (anything else).
enum class AiPreset { Recommended, All, Custom };
// 2.2: the Effects page's set (core/effect_groups.hpp) - the card's size picks which effects are on, its groups
// (light, water...) each on or off with a strength; custom: every switch as written below.
enum class EffectPreset { Auto, Off, Weak, Medium, Strong, Custom };

// [effects] 2.2.1: the picture's fixes a group of their own; 2.6.22: fourteen, by what the eye is on (the user:
// «непонятно что где искать»), the ten before read from an old file (legacyGroups) until written into the effects
constexpr int kEffectGroups = 14;
constexpr int kOldEffectGroups = 10;

// 3.0.18-beta.183: [effects] skill_looks (EffectSettings::skillLooks)
enum SkillLooks : int { kSkillOriginal = 0, kSkillImproved = 1, kSkillRedrawn = 2, kSkillSoft = 3 };

const char* apiToken(Api v);
const char* displayModeToken(DisplayMode v);
const char* uiFilterToken(UiFilter v);
const char* windowKeysToken(WindowKeys v);
const char* walkLookToken(WalkLook v);
const char* cursorLookToken(CursorLook v);
const char* targetRingToken(TargetRing v);
const char* partyBuffsToken(PartyBuffs v);
const char* numberStyleToken(NumberStyle v);
const char* numberMotionToken(NumberMotion v);
const char* hpBarsToken(HpBars v);
// 3.0.29-beta.78: [interface] exp_bars_look - the experience along the screen's bottom edge (core/exp_strip): two thin
// lines as before; the base's bar and the job's side by side, or one under the other, each with its words in it
enum class ExpBarsLook : uint8_t { Thin, Row, Two };
const char* expBarsLookToken(ExpBarsLook v);
// 3.0.29-beta.62: [interface] exp_gain_look - a kill's experience over the monster (core/exp_digits): a line of words
// as before, the game's digits as a heal's or as a hit's; .74: into the experience's bar at the screen's foot
enum class ExpGainLook : uint8_t { Words, Heal, Damage, Bar };
const char* expGainLookToken(ExpGainLook v);
// 3.0.29-beta.76: [interface] exp_gain_back - what stands behind these numbers (core/exp_back): nothing, a star each as
// a critical hit's, one star behind both, a light with rays each, a dark ribbon
enum class ExpGainBack : uint8_t { None, Stars, Star, Rays, Ribbon };
const char* expGainBackToken(ExpGainBack v);
// 3.0.29-beta.62: [interface] map_title - the place's name on entering it (core/map_title)
enum class MapTitleLook : uint8_t { Off, Ribbon, Letters, Plate };
const char* mapTitleToken(MapTitleLook v);
const char* mobHpToken(MobHp v);
const char* wayOnGroundToken(WayOnGround v);
const char* buffsLookToken(BuffsLook v);
const char* buffsOverflowToken(BuffsOverflow v);
const char* characterLookToken(CharacterLook v);
const char* circleLookToken(CircleLook v);
const char* circleInsideToken(CircleInside v);
const char* panelLayoutToken(PanelLayout v);
const char* dpiAwareToken(DpiAware v);

}  // namespace uagfx
