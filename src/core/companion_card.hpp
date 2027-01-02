#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/window_spots.hpp"

namespace uagfx::companion {

// 3.0.11-beta.160 and .161 (task 9 of the remaining windows): the game's windows of a homunculus (Alt+R; UI window
// 0x71, FUN_00467210 / FUN_00466be0) and of a mercenary (Ctrl+R; 0x84, FUN_00468100 / FUN_00467be0) in our style - the
// name and the level, HP and SP as bars, the eight stats (ATK MATK HIT CRIT DEF MDEF FLEE ASPD), the skills; a
// homunculus' experience and fullness (0-100) as bars too, its closeness (0-1000, the game's eight words) and its meal;
// a mercenary's contract, loyalty, summons and kills. 3.0.29-beta.58 (the audit 31.12, task 16): one window for the
// two, who had each its own, word for word. The parts that need no Windows (win/companion_window).
enum class Who : uint8_t { Homun, Merc };

enum class Kind : uint8_t { Archer, Spearman, Swordsman };
// A mercenary's by its class, as the game's own title (FUN_00467be0): 6017-6026 archers, 6037-6046 swordsmen, else
// spearmen (6027-6036). 3.0.29-beta.83: till then the last two the wrong way round
Kind kindOf(int cls);

// 3.0.16-beta.31: what the game's own skills window (UI windows 0x72 / 0x85, class 0x69B9D0 in its kinds 1 and 2,
// FUN_004bdd90) did for them - the level a skill is used at, chosen; a skill dragged on to the hotbar
struct Skill {
    std::string name;  // UTF-8
    int level = 0, use = 0;
    bool up = false;      // can rise (the server's flag): a «+» with points left
    bool usable = true;   // in the game's own list: used, dragged; else only told of by the server (0x029d)
};
struct Info {
    Who who = Who::Homun;
    std::string name;  // UTF-8
    int level = 0, hp = 0, maxHp = 0, sp = 0, maxSp = 0;
    int stats[7] = {};  // ATK MATK HIT CRIT DEF MDEF FLEE
    int delay = 0;      // the game's between two attacks: shown as aspd()
    std::vector<Skill> skills;
    long long exp = 0, maxExp = 0;  // a homunculus'
    int hunger = 0, intimacy = 0, points = 0;
    Kind kind = Kind::Swordsman;  // a mercenary's
    std::string ends;             // the contract's end, as its window part writes it
    int loyalty = 0, summons = 0, kills = 0;
};
uint64_t keyOf(const Info& i);

int intimacyState(int intimacy);  // 0 hostile ... 6 loyal, 7 unknown (the game's 3/10/100/250/750/910/1000)
int aspd(int delay);
std::string skillName(int id);  // a homunculus' (8001-8016) as the server's skill_db names it; "" else
// The level a skill is used at: the game's stored one while it is 1..level, else the skill's own
int useOf(int stored, int level);
int stepped(int use, int level, int by);           // a step down or up, within 1..level
bool usable(const Info& i, int row);               // learned, and in the game's own list (3.0.29-beta.59)
bool rises(const Info& i, int row);                // its «+» is there
bool stepsUse(const Info& i, int row);             // ... the ‹ and › of its use level
std::string levelWords(const Skill& k);            // «3», «1/3» - used at 1 of its 3

enum class Part : uint8_t { None, Close, Feed, Remove, Plus, Less, More, Skill, Title, Body };
struct Hit {
    Part part = Part::None;
    int index = -1;  // a skill's row
    bool operator==(const Hit& o) const { return part == o.part && index == o.index; }
};
int gameButton(Who who, Part part);  // the game's own window's under that part; 0 none
struct Show {
    Hit over;          // what the mouse points at
    bool pad = false;  // the controller (or the keys) drives it: its place lit, its buttons told
    bool sony = false, keys = false;
    int row = -1;      // its place: a skill's row; -1 «Нагодувати», a mercenary's none
};
uint64_t keyOf(const Show& s);
// The controller's place a step down or up; 0: there still, the rows being others. A mercenary's rows: the usable ones
int rowFrom(const Info& i, int row, int by);

// 3.0.29-beta.79: a mercenary the game has no more - killed, its contract over, out of sight. One back soon (a walk it
// lagged in) finds its window as it was; else the window is closed for good, as the game closes a homunculus'.
// 3.0.29-beta.80: a map's change takes all of the game's windows away - one that was open then is opened again as its
// companion is back, as the bag and the equipment stay. Counted by the frames drawn of the map.
// 3.0.29-beta.81: nothing is decided while the game's map start runs. uaRO.exe drops its windows before the loading
// picture and takes its «there» back at the start's very end (0x559030, FUN_0055a5b0): in the picture's frames the
// companion is the old map's yet, and a window opened then went away again with the start's end
constexpr uint64_t kBackMs = 5000;
enum class Turn : uint8_t { Stay, Open, Close };
class Attendance {
public:
    struct Seen {               // what a frame finds
        bool starting = false;  // the game's map start runs: its loading picture is what is drawn
        bool window = false;    // the game's window of the companion is there
        bool there = false;     // the game has the companion
    };
    void mapChange(bool open);  // another map (or this one anew) begins: was its window open
    Turn turn(const Seen& now, uint64_t nowMs);  // each frame; Open and Close are told once

private:
    uint64_t last_ = 0, away_ = 0, carriedFor_ = 0;
    bool carried_ = false;
};

struct Texts {
    std::string title, level, remove, skillsHead, skillLevel;  // level, skillLevel: «Рівень {1}»
    std::string feed, hunger, closeness, close;                // a homunculus'; close: its closeness' word
    std::string facts[4];                                      // a mercenary's: the contract, loyalty, summons, kills
    std::string use, raise, shut;                              // the controller's buttons
};
using Layout = panel::Spots<Hit>;

}  // namespace uagfx::companion
