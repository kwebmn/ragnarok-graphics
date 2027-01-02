#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/companion_card.hpp"
#include "win/game_wnd.hpp"

namespace uagfx::win::companionwin {

using companion::Who;

// The game's own windows of them (the manager's place, class, SendMsg), their numbers
constexpr gamewnd::Known kHomun{gamewnd::kManager + 0x1E4, 0x6981A0, 0x467210};
constexpr gamewnd::Known kMerc{gamewnd::kManager + 0x1EC, 0x6982D0, 0x468100};
constexpr int kHomunWindow = 0x71, kMercWindow = 0x84, kMercSkillsWindow = 0x85;

// 3.0.29-beta.58 (the audit 31.12, task 16): what uaRO.exe keeps of a homunculus (at 0x772E38, the server's 0x022e)
// and of a mercenary (0x772EE0), laid out alike: the name (24 bytes), the stats (ATK MATK HIT CRIT DEF MDEF FLEE), the
// delay of its attack, a word that is -1 while nothing is known of it (a mercenary's its class), the level, HP, its
// most, SP, its most - then its own five
struct Facts {
    char name[32] = {};
    int32_t stats[7] = {}, delay = 0, known = -1, level = 0, hp = 0, maxHp = 0, sp = 0, maxSp = 0;
    int32_t own[5] = {};
    bool here() const { return known != -1; }
    std::string words(unsigned codePage) const;  // its name, UTF-8
};
// A homunculus' own: its experience, the most of it, fullness, -, closeness; a mercenary's: loyalty, summons, kills, -,
// the contract's end (a 32-bit time_t)
enum Own : size_t {
    kExp = 0, kMaxExp = 1, kHunger = 2, kIntimacy = 4,
    kLoyalty = 0, kSummons = 1, kKills = 2, kEnds = 4
};
Facts facts(Who w);

// 3.0.29-beta.79: an actor gone from the sight (the server's 0x0080, before the game reads it). uaRO.exe FUN_0054cfc0
// closes a homunculus' windows at that and takes its «there» back; for a mercenary the same stands under a comparison
// with the wrong number, which never holds - one killed in a fight, or its contract over, stayed in its block and its
// window as if alive. So it is taken back here. One seen again (back from out of the sight) the game itself calls hired
// anew, by the packet it is shown by
void gone(uint32_t unit);
// The game's «it is there», which its Alt+R and Ctrl+R look at. Taken back at a map's start, set again as the server
// tells of it there
bool present(Who w);

// 3.0.16-beta.31 (the owner: «делай» - the homunculus' and the mercenary's skills in the new style): their skills as
// the game keeps them and what its own skills window (UI windows 0x72 / 0x85: class 0x69B9D0 in its kinds 1 and 2,
// FUN_004bdd90) does with them. uaRO.exe's: the lists (std::lists of the server's 0x0235 / 0x029d, FUN_005891e0: at
// 0x771438 / 0x771444, a node's record at +8 - 1, the id, its kind, level, SP, can rise, range - its name at +0x24),
// the levels they are used at (the session's +0x574 / +0x584, an int each by id - 8000 / - 0x2008: FUN_00639860 /
// FUN_006398b0); the game mode's SendMsg 0x7E uses one (its record, the level), 0x4A raises a homunculus' (0x0112),
// 0xCB / 0x10B drag one (id, name, level - the drag's kinds 0xF / 0x11, as 0x51 a character's), 0x12 lets the drag go
// at the game's cursor (on to the hotbar: its drop FUN_0046dae0 takes both kinds). Each asked for by its id: its
// record found anew at that very moment. On the game's thread.
struct GameSkill {
    uint32_t node = 0;
    int id = 0, level = 0;
    bool up = false;
};
std::vector<GameSkill> skills(Who w);
std::string skillName(Who w, int id);  // as the server's skill_db names it; "#id" one it does not know
int storedUse(Who w, int id);  // 0 none kept
bool setUse(Who w, int id, int level);
bool use(Who w, int id, int level);
bool raise(int id);
const char* drop(Who w, int id, int level);  // what came of it, for the log

// 3.0.11-beta.218: a mercenary's skills as the server listed them (0x029d, core/merc_packet): told of while the game's
// own list has none
void skillsSeen(const uint8_t* packet, size_t size);
const std::vector<companion::Skill>& seen();

}  // namespace uagfx::win::companionwin
