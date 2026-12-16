#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "core/window_sizes.hpp"
#include "core/window_panel.hpp"

namespace uagfx::itemwin {

// 3.0.11-beta.42 (stage 8 of the new interface, its windows; the owner: «делай окна»): «Речі» (Alt+E) redrawn in
// style A (the concept's v17_windows): its tabs as the game's window has them (the items, the gear, the rest), a search
// by the name, a grid of eight cells a row (the game's icons, their counts on dark plates), the weight's bar and the
// zeny under it. The game's own window stays the game's (win/item_window): a double click uses or wears as its own,
// a press drags as its own, a right click its item's card. The parts that need no Windows; the words by GDI.

struct Item {
    int index = 0;     // the bag's place (the packets' item index)
    int id = 0;        // the item's number
    int type = 0;      // the game's kind of it (ITEM_INFO + 0)
    int count = 0;
    int location = 0;  // where it is worn (0 not gear)
    int refine = 0;
    bool identified = true;
    std::string name;  // UTF-8
    std::string plain;  // 3.0.26-beta.7: its own name alone (no cards, no slots) - «[Name]» into the chat's line
    const panel::Picture* icon = nullptr;  // iconSide() square, premultiplied
    // 3.0.11-beta.112 (question 3 «да»): come into the bag since it was last pointed at - «нове» over its cell's
    // corner, its tab's count of them
    bool fresh = false;
    bool starred = false;  // 3.0.11-beta.113: in «★» (its star in its cell's corner)
    // 3.0.11-beta.118 (the owner: «нету стрел»): the arrows worn - they stay in the bag (the game's own window lists
    // them); a green «E» in its cell's corner, «вдягнуто» first in its tip
    bool worn = false;
    // 3.0.11-beta.285 (the owner's feature 13): gear against the one worn where it goes - its tip's third line
    // («Замість +4 Knife: ATK 17 → 25 (+8)», core/gear_compare); "" none
    std::string compare;
    // 3.0.27-beta.13 (RO Classic+ idea 18, [interface] gear_bonuses): the bonuses of it and its cards against the
    // worn one's - «Краще: LUK +4 · MDEF +5», «Гірше: STR −2» (core/gear_compare bonusLines); "" none
    std::string gains, losses;
    // 3.0.11-beta.287 (the owner's feature 14): the site's market - «Ринок: від 12 000 z · лотів 3»
    std::string market;
    // 3.0.25-beta.23 (RO Classic+ 7): the blacksmith's chance - «Заточка до +5: 60 % · невдача зламає річ»
    // ([interface] refine_chance, win/chances_watch); "" none
    std::string chance;
    uint32_t elementRgb = 0;  // 3.0.18-beta.144: its element's colour (0 none) - a dot in its cell, its tip's name
    // 3.0.25-beta.22: its slots (ITEM_INFO + 0x1C) - the collection book's cards (win/collection_watch)
    int cards[4] = {};
};

// 3.0.19-beta.47 (R-XHRKGN: «Речі» 1-3 ms and «Склад» 1.2-2 ms a frame on a laptop - each frame a key string of every
// thing made anew): the things' key for a window's picture - their places, numbers, counts, refines, identified, icon
// there, worn, starred, in their order - as one number (FNV-1a)
uint64_t keyOf(const std::vector<Item>& items);

// 3.0.11-beta.113 (the concept «Концепция окон и инвентаря», question 9 «давай»): «Усе», «Витратне» (potions, food,
// scrolls), «Спорядження» (weapons, armour, the ammo), «Карти», «Різне» (the rest), «★» (the starred ones)
enum class Tab : uint8_t { All, Use, Gear, Cards, Etc, Starred };
constexpr int kTabs = 6;
// A thing's own tab - as the game's window sorts them (FUN_004ba410): 0, 1, 2, 0x12 to use; 4, 5, 8, 9, 0xB-0xF the
// gear, the ammo (10, 0x11) with it now; 6 the cards; the rest
Tab tabOf(int type);
// 3.0.24-beta.136 (R-DZPF2T, the tester's guild storage: clothes under «Витратне»): a thing the game's own list does
// not hold, its kind from the server's list (its byte +4) as the game's - worn somewhere: the gear; 0, 2, 11 (used,
// used later), 18 to use; 6 a card; 10 the ammo; 4, 5, 8 the gear; the rest «Різне»
int kindOfServer(int serverType, int places);
enum class Use : uint8_t { None, Use, Confirm, Wear, Card, Ammo };  // Confirm: used after a second ask
// What a double click does with it, as the game's window (FUN_004b9a10): the items used, the gear worn (identified
// only), a card into a slot, the arrows worn
Use useOf(const Item& it);
// The tab's items whose names hold the search's words (any case), in the bag's order: their places in `items` («Усе»
// all of them, «★» the starred)
std::vector<int> shownOf(const std::vector<Item>& items, Tab tab, const std::string& search);
// 3.0.24-beta.51 (the audit 28.11, S1: «Склад» - no sort, no «покласти все», no «взяти все»): the shown in order -
// the tabs' order (to use, gear, cards, the rest), then by name (any case), a higher refine first, then the place
std::vector<int> sortedOf(const std::vector<Item>& items, const std::vector<int>& shown);
// The bag's things of `tab` to put away whole: their places and counts - the worn and the starred stay
std::vector<std::pair<int, int>> toPut(const std::vector<Item>& bag, Tab tab);
// 3.0.11-beta.113: the starred things of each character - uaro-graphics\items-starred.txt, a line each: its name, a
// tab, the items' numbers comma separated (none: no line)
std::set<int> starredOf(const std::string& text, const std::string& who);
std::string withStarred(const std::string& text, const std::string& who, const std::set<int>& ids);
std::string lowered(const std::string& utf8);  // the Latin and Cyrillic letters small

using Measure = std::function<float(const std::string& utf8, float px, bool bold)>;
int iconSide(float scale);  // 32 at scale 1

struct Texts {
    std::string title, hotkey;  // «Речі», «Alt+E»
    std::string tabs[kTabs];    // «Усе», «Витратне», «Спорядж.», «Карти», «Різне», «Обране» (3.0.24-beta.20: a word)
    std::string search;         // «Пошук за назвою»
    std::string weight;         // «Вага»
    std::string use, wear, card, info;  // the tip's: «двічі клік — використати», ... «ПКМ — опис»
    std::string fresh;                  // 3.0.11-beta.112: «нове»
    std::string all;  // 3.0.11-beta.115: set - every thing's tip says it («Склад»: «двічі клік — у сумку»)
    std::string worn;  // 3.0.11-beta.118: «вдягнуто»
    // 3.0.24-beta.20 (docs/superpowers/specs/2026-11-27-item-windows-redesign-design.md, «Общие детали»): the keys'
    // hint under the grid (core/item_ui hintOf), "" none
    std::string keys;
};

// 3.0.11-beta.44 (the owner: «когда использую какую-то вещь, она просто пропадает. нету никакой анимации»): a used
// item's cell answers for 0.6 s - a gold ring opening out of it, its icon lit and then, the last one gone, fading
// out of the empty cell, a word (−1, worn) rising over it
struct Flash {
    panel::Box cell;                       // where it was used (the window's pixels)
    const panel::Picture* icon = nullptr;  // drawn fading while its cell shows nothing
    float t = 0;                           // 0..1 of its time
    std::string label;
    uint32_t rgb = 0xF3C653;
};
constexpr float kFlashMs = 600;

struct Show {
    std::vector<Flash> flashes;  // 3.0.11-beta.44
    Tab tab = Tab::All;
    int scroll = 0;     // rows down
    int hover = -1;     // the cell pointed at (of the shown)
    bool tip = true;    // 3.0.11-beta.51: its tip (the concept's: after 0.4 s pointed at)
    int hoverTab = -1;
    bool hoverClose = false;
    bool typing = false;  // the search has the keys
    bool dropping = false;  // 3.0.11-beta.110: a worn thing dragged out of «Спорядження» - the grid lit (taken off)
    std::string search;   // UTF-8
    bool caretOn = true;
    // 3.0.11-beta.286 (the owner's feature 15): while searching - where else such things lie («Ще: Склад ×12 · Анна
    // ×3», core/stash_book), in the footer instead of the weight and the zeny; "" none
    std::string also;
    int weight = 0, weightMost = 0;  // 3.0.11-beta.115: «Склад» - its places used of the most
    // 3.0.11-beta.139: the server's overweight state (1 no regen - uaRO from 70 %, 2 the 90 % one, 0 none) - the bar's
    // colour; < 0 not known (and «Склад»): by the share, 50 % and 90 %
    int overweight = -1;
    long long zeny = 0;              // < 0: none shown («Склад»)
    // 3.0.18-beta.155 (the owner: things picked with Ctrl and moved together): the picked ones' places (each cell's
    // gold mark) and the footer's button for them («Забрати вибране (3)»; "" none)
    std::vector<int> picked;
    std::string pickedText;
};

struct Layout {
    float s = 1;
    int x = 0, y = 0, w = 0, h = 0;  // the picture in the target
    int columns = 8, rows = 5;
    panel::Box glass, title, close, tabsRow, search, grid, footer, bar;
    panel::Box picked;  // 3.0.18-beta.155: the footer's button for the things picked (0 wide: none)
    std::vector<panel::Box> tabs, cells;  // the cells shown (columns x rows)
    std::vector<panel::Box> acts;         // 3.0.24-beta.51: the window's own buttons (the storage's), as laid out
};
// 3.0.24-beta.48 (the audit 28.11, the owner's «сделать»): its own columns and rows (the corner's whole cells; 8 x 5
// when none kept) - each cell the same size, the window wider and taller for more
Layout layout(int x, int y, float scale, const Texts& t, const Measure& m,
              windowsizes::Cells cells = windowsizes::Cells{8, 5});
float cellStep(float scale);  // a cell with its gap, the window's pixels (the corner's whole cells)
int mostScroll(const Layout& L, size_t count);

// 3.0.11-beta.113: Star; 3.0.18-beta.155: Picked - the footer's button for the things picked; 3.0.18-beta.204: Scroll -
// the scroll bar's strip beside the grid
enum class Part : uint8_t { None, Close, Tab, Search, Cell, Grid, Title, Body, Star, Picked, Scroll, Act };
struct Hit {
    Part part = Part::None;
    int index = -1;  // a tab's; a cell's (of the shown, the scroll counted)
};
Hit hitTest(const Layout& L, size_t shownCount, int scroll, float x, float y);

// 3.0.18-beta.204 (a tester: «а скрол еще не працює» - «Склад»'s bar was only drawn): the scroll bar beside the grid
// taken by the mouse - its strip (from the grid's right edge, 16 wide at scale 1, as tall as the grid) and the thumb in
// it where the bar draws it (its height the rows in sight of all); both 0 wide when everything shows
struct ScrollBar {
    panel::Box track, thumb;
};
ScrollBar scrollBar(const Layout& L, size_t shownCount, int scroll);
// the scroll that puts the thumb's top `grab` pixels above `y` (where it is held), within its ends
int scrollFor(const Layout& L, size_t shownCount, float y, float grab);
// The thumb held: pressed on it - kept and dragged from where it was taken; on the strip - it jumps there (its middle
// under the pointer) and is held on
struct BarDrag {
    bool on = false;
    float grab = 0;
    bool press(const Layout& L, size_t shownCount, int& scroll, float y);  // false: nothing to scroll
    void move(const Layout& L, size_t shownCount, int& scroll, float y) const;
    void release() { on = false; }
};
// 3.0.11-beta.196: the cell a hit points at - on its star too (its ☆ stays to be pressed); -1 none
inline int pointedCell(const Hit& h) { return h.part == Part::Cell || h.part == Part::Star ? h.index : -1; }


enum class Align : uint8_t { Left, Right, Center };
struct Words {
    panel::Box box;
    std::string text;
    uint32_t rgb = 0xEEF2F8;
    float px = 12;
    bool bold = false;
    Align align = Align::Left;
};
// 3.0.18-beta.27 (uaUI's grid, docs/superpowers/plans/2026-11-09-uaui-migration.md stage 5): every part paint()
// draws, placed - the window's pixels; w 0: not there
enum class Tone : uint8_t { Green, Gold, Red };
struct CellView {
    panel::Box box;
    int item = -1;  // its thing (items' index); -1 an empty cell
    bool hot = false;
    const panel::Picture* icon = nullptr;
    float iconX = 0, iconY = 0, iconOpacity = 1;  // the icon's top left (centred in the cell)
    panel::Box count, refine, fresh;  // the plates under the words
};
struct FlashView {
    panel::Box cell, ring;
    float fill = 0, ringAlpha = 0, iconAlpha = 0;  // the gold over the cell, its ring, its icon (an empty cell's)
    const panel::Picture* icon = nullptr;
};
struct View {
    std::vector<CellView> cells;
    std::vector<FlashView> flashes;
    panel::Box tabLine, caret, scroll, fill, tip, searchIcon;
    Tone fillTone = Tone::Green;
    bool bar = true;  // the weight's bar (not while «Ще» shows)
};
// 3.0.18-beta.94: a pointed thing's tip, its two first lines (its name and count; what the clicks do)
std::string tipFirst(const Item& it);
std::string tipSecond(const Item& it, const Texts& t);
std::string nameOf(const Item& it);  // «+7 Sword», its count after a stack's: «Red Potion ×38»
std::string grouped(long long n);

// 3.0.18-beta.224 (R-5K5NRW «пише що успіх, але не вдягається»: «вдягнуто» rose over the cell at the double click,
// before the server answered - a level too low refused it after): a wear asked, its answer read from the bag - the
// thing gone from it (arrows: marked worn) is worn; still there kWaitMs on, refused
class WearWatch {
public:
    enum class Answer : uint8_t { None, Worn, Refused };
    static constexpr uint64_t kWaitMs = 1500;
    void asked(int index, bool ammo, uint64_t now);
    // `inBag(index)`: the bag holds it not worn; `wornAmmo(index)`: arrows marked worn. Worn or Refused once each ask
    Answer check(const std::function<bool(int)>& inBag, const std::function<bool(int)>& wornAmmo, uint64_t now);
    bool waiting() const { return index_ > 0; }

private:
    int index_ = 0;
    bool ammo_ = false;
    uint64_t at_ = 0;
};

}  // namespace uagfx::itemwin
