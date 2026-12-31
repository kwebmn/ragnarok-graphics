#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/pad_glyphs.hpp"
#include "core/skill_tree_view.hpp"
#include "core/window_panel.hpp"

namespace uagfx::skillwin {

// «Навички» (Alt+S; 3.0.11-beta.96, the owner: «доделаем окна интерфейсов и сделаем поддержку в них геймпада») - a tab
// for each job the character passed through (the server's skill tree), as a list or as the tree itself: a skill's
// icon, its name and what it is, the level it is used at, «learned/most», a «+» where the server lets a point raise
// it. What it shows, where the scrolled parts of it are and what a press finds; its look is uikit/skills_live's, the
// skills win/skill_tabs reads.
constexpr int kRows = 8;  // of a list, unless its corner is pulled; of the tree always
// 3.0.24-beta.50 (the audit 28.11: a novice's two skills in a list eight rows tall): as tall as the biggest tab
constexpr int kLeastRows = 4;

// Why a skill is not the player's to raise: the server sends one only once its requirements are met
// (pc_calc_skilltree), never a quest, wedding or Soul Link one by them, and not the next job's while the points of the
// job before are left (player_skillup_limit). NextJob - of a job the character may change to
enum class Lock : uint8_t { None, Needs, Quest, Wedding, SoulLink, Earlier, NextJob };

struct Skill {
    int id = 0;
    std::string name, aegis;
    std::string needs;                     // «Bash 5, Provoke 5» - what an unlearned one waits for
    int type = 0;                          // 0 passive, 1 an enemy, 2 the ground, 4 oneself, 16 a friend, 32 a trap
    int level = 0, most = 0, use = 0;      // learned, its most (0 not known), the level it is used at
    int sp = 0, range = 0;
    bool up = false;                       // the server lets a point raise it
    Lock lock = Lock::None;                // not None: after the sent ones, dimmed, no «+»
    std::string lockJob;                   // Lock::Earlier: the job whose points come first
    std::vector<std::pair<int, int>> req;  // what it needs: a skill, its level
    int target = 0;                        // the level planned (core/skill_plan); 0 none
    std::vector<int> spLevels;             // SP by level (the server's table)
    std::vector<std::string> desc;         // the game's description, its lines
    const panel::Picture* icon = nullptr;  // at iconSide()
    bool sent = false;                     // the game has it: it can be used and dragged
};
struct Tab {
    std::string name;  // the job's
    std::vector<Skill> skills;
    // 3.0.11-beta.226 («Наступна»): the next job's new skills; of two jobs both named over the list, one shown
    std::vector<std::string> choices{};
    int chosen = 0;
};
struct Data {
    std::vector<Tab> tabs;
    int points = 0;      // the free ones
    std::string notice;  // over the list: why skills are closed, or the plan stopped
};

struct Texts {
    std::string title, hotkey;
    std::string points, drag;                              // «Вільних очок: {1}», the mouse's hint
    std::string passive, enemy, ground, self, ally, trap;  // what a skill is used on
    std::string sp, range, needs, unlearned;               // «SP {1}», «дальність {1}», «Потрібно: {1}», ...
    std::string quest, wedding, soulLink, earlier, afterChange;  // why it is closed; earlier: «... очки {1}»
    std::string use, raise, lower, assign, close;                // the controller's
    std::string list, tree, plan, apply, applying, reset;        // the buttons'
    std::string planned, path;                                   // «У плані: {1}», «До {1} — ще очок: {2}»
    std::string levelOf, needsHead, unlocks, spByLevel, sideHint;  // a skill's facts
};

const Tab* tabOf(const Data& d, int tab);              // null: none at all
const Skill* skillAt(const Data& d, int tab, int index);
bool canRaise(const Skill& k, int points);             // a free point and the server's leave, below its most
bool plusOn(const Data& d, const Skill& k, bool plan);  // in the plan: one more level fits it
bool usable(const Skill& k);                           // learned and not passive
std::string info(const Skill& k, const Texts& t);      // the line under its name
std::string levelText(const Skill& k);                 // «3/10», the planned one where there is
std::string pointsText(const Data& d, const Texts& t);   // the free ones, less what the plan takes
std::string plannedText(const Data& d, const Texts& t);  // ... which is; "" nothing
std::vector<const Skill*> opens(const Data& d, int id);  // the first five that need it, on any tab
// 3.0.24-beta.27 (the owner: «описание — отдельным окошком по ПКМ»): the skill's facts for its card
std::vector<std::string> cardFacts(const Data& d, const Texts& t, int skill);

enum class Part : uint8_t {
    None, Close, Tab, Row, Plus, Less, More, Title, Body, ViewList, ViewTree, View, Plan, Minus, Apply, Reset, Choice,
    BarV, BarH
};
struct Hit {
    Part part = Part::None;
    int index = -1;  // a tab's, a choice's; for a row's parts the skill's in its tab
    bool operator==(const Hit& o) const { return part == o.part && index == o.index; }
};

struct Show {
    int rows = kRows;  // the most of the list: its corner's
    int tab = 0, scroll = 0;
    Hit hover;
    int focus = -1;  // the skill last taken: pressed, or gone to by the controller
    bool pad = false, sony = false, keys = false;
    bool tree = false;
    float treeX = 0, treeY = 0;  // how far it is scrolled, at scale 1
    bool plan = false, applying = false;
};
uint64_t keyOf(const Data& d);
uint64_t keyOf(const Show& sh);
int litOf(const Show& sh);  // the skill pointed at, else the one in focus: the tree's facts are its
// What a button does for the skill in focus, as its hints have it - none that would do nothing
struct PadHint {
    padglyph::Button button;
    const std::string* words;
};
std::vector<PadHint> padHints(const Data& d, const Show& sh, const Texts& t);

struct Cell {  // a skill on the screen and its parts (w 0: none)
    int index = 0;
    panel::Box box, icon, plus, minus, less, more;
};
struct Layout : panel::Standing {
    float s = 1;
    int tab = 0, first = 0, shown = kRows;  // the tab; the list's first skill, the rows it is tall
    bool tree = false;
    skilltreeview::Plan plan;                            // the diagram, from its own corner
    float scrollX = 0, scrollY = 0, maxX = 0, maxY = 0;  // ... how far it is scrolled and can be
    // taken from the document (uikit::skills::refit); the size of the tree's `view` is known before it
    panel::Box title, close, planButton, viewList, viewTree, apply, reset, view, scroll, scrollH;
    std::vector<panel::Box> tabs, choices;
    std::vector<Cell> cells;
};
Layout layout(float scale, const Data& d, const Show& sh);
Hit hitTest(const Layout& L, float x, float y);
panel::Box iconBox(const Layout& L, int index);  // w 0: not on the screen

int listRows(const Data& d, int most);
int iconSide(float scale);
float rowStep(float scale);  // a row's height: the corner's step

// ---- its scrolled parts ----

bool inSight(Show& sh, const Data& d, const Layout& L);  // scrolled to the skill in focus; true: it had to be
void scrollTree(Show& sh, const Layout& L, float dx, float dy);
// A notch: the list by three rows; the tree up and down, sideways with Shift or when it cannot go down
void wheel(Show& sh, const Data& d, const Layout& L, bool up, bool shift);
// 3.0.11-beta.245 (R-YCYYXU: «скрол не крутится внизу»): a scroll bar taken at (x, y) - its thumb's middle goes there
void barTo(Show& sh, const Data& d, const Layout& L, bool level, float x, float y);
struct Thumb {
    float at = 0, size = 0;  // shares of its track
};
Thumb thumbOf(const Layout& L, const Data& d, bool level);  // size 0: nothing to scroll
// 3.0.11-beta.227: the skill the controller goes to in the tree - the nearest that way, across counted twice
int treeStep(const Layout& L, int from, int dx, int dy);

}  // namespace uagfx::skillwin
