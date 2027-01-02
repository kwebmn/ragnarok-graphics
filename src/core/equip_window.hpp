#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "core/pad_glyphs.hpp"
#include "core/window_panel.hpp"

namespace uagfx::equipwin {

// 3.0.11-beta.97 (the owner: «доделаем окна интерфейсов и сделаем поддержку в них геймпада»): «Спорядження» (Alt+Q) -
// five slots each side of the character, the ammo under the left ones, the character's sets under them all. A worn
// thing's icon, its refine and name, dots for its card slots (gold where a card sits). The controller's A on an empty
// slot (X on a full one) lists what of the bag goes there. Here what needs no Windows: its parts, what it shows, what
// each button does; laid out by uikit/equip_live, the game's side in win/equip_window.
constexpr int kSlots = 11;
enum Slot : int { HeadMid, HeadLow, Armor, Garment, AccL, HeadTop, Weapon, Shield, Shoes, AccR, Ammo };
extern const uint32_t kBits[kSlots];  // each slot's worn-location bit (the game's: 0x200 the middle head ...)

// 3.0.18-beta.110 (the owner: «максимально похожем на оригинальный вариант»): the game's own window's columns, top down
constexpr int kLeftColumn[5] = {HeadTop, HeadLow, Weapon, Garment, AccR};
constexpr int kRightColumn[5] = {HeadMid, Armor, Shield, Shoes, AccL};
// 3.0.18-beta.225: the sets' rows under the ammo, kSlots + 0..kSetRows-1 in the controller's steps (equipsets kSets)
constexpr int kSetRows = 3;
// The controller's step from a slot (dx, dy: -1, 0, 1) - down a column, across to its row's twin, the ammo under both,
// the sets' rows under it
int padStep(int slot, int dx, int dy);
std::vector<int> slotsOf(uint32_t location);  // the slots a thing worn there fills, the one showing it first
bool fits(uint32_t location, int slot);       // a thing of the bag that goes there
// 3.0.29-beta.55: the place the server is told for a thing put into `slot` - that slot's own when it goes there: told
// all the thing's places, the server chooses between the two rings' (and an assassin's two hands) by itself
uint32_t placeIn(uint32_t location, int slot);
// Each slot what is worn fills: tell(slot, thing, whether it is shown there first - else the other place it takes)
template <class Thing, class Tell>
void eachSlot(const std::vector<Thing>& worn, const Tell& tell) {
    for (const Thing& t : worn) {
        bool first = true;
        for (const int slot : slotsOf(t.worn)) tell(slot, t, first), first = false;
    }
}

struct Worn {
    int index = 0, id = 0, refine = 0, slots = 0, count = 0;
    uint32_t location = 0;  // where it is worn
    int cards[4] = {};
    bool identified = true;
    bool spill = false;  // shown in another slot already (a two-handed weapon's shield): dimmed here
    std::string name;
    const panel::Picture* icon = nullptr;
    int element = 0;     // 3.0.18-beta.146: core/item_elements, 0 none
    std::string chance;  // 3.0.25-beta.23 (RO Classic+ 7): «до +5: 60 %» after its slot's name ("" none)
};
struct Pick {  // a thing of the bag that fits the slot being filled
    int index = 0, id = 0, refine = 0;
    uint32_t location = 0;
    std::string name;
    const panel::Picture* icon = nullptr;
};
// 3.0.18-beta.114: what the game's own window's one button takes off (each by the character's options)
enum class Mount : uint8_t { None, Cart, Falcon, Peco };
Mount mountOf(uint32_t options);
struct SetRow {  // 3.0.18-beta.220: a set of gear - its things' icons and words
    std::vector<const panel::Picture*> icons;
    std::string things;
    bool kept = false, worn = false;  // something is kept in it; all of it is worn now
};
struct Data {
    Worn slots[kSlots];
    std::vector<Pick> picks;
    const panel::Picture* figure = nullptr;  // the character: from its sprites (it turns), else its portrait
    int figureMade = 0;                      // ... how many times made: the next one stands at the same address
    bool turns = false;
    Mount mount = Mount::None;
    SetRow sets[kSetRows];
    std::string setsNote;  // what came of the last press on the sets, for a while
};
uint64_t keyOf(const Data& d);

struct Texts {
    std::string title, hotkey;
    std::string labels[kSlots];
    std::string empty, cards, drag;  // «—», «Кружечки — слоти карток», what the mouse does
    std::string pickNone;            // «Нічого не підходить»
    std::string choose;              // 3.0.29-beta.73: «вибрати із сумки», an empty slot's under the mouse
    std::string takenBy;             // 3.0.24-beta.47: «Зайнято: {1}» - a two-hander's or a full helm's other place
    std::string mountOff[4], yes, no;  // by Mount: «Зняти візок», «Відпустити сокола», «Злізти з Пеко»
    std::string setsTitle, setsHint, setPut, setWorn, setKeep, setClear, setEmpty;
    std::string off, put, change, card, close, back;  // the controller's
};

enum class Part : uint8_t {
    None, Close, Slot, Pick, Title, Body,
    TurnLeft, TurnRight,        // the character turned
    Mount, MountYes, MountNo,   // the cart, the falcon, the Peco: its sign, and what it asks
    SetPut, SetKeep, SetClear,  // a set's row's
    List                        // the ground of the list of what fits: its title, beside its things
};
struct Hit {
    Part part = Part::None;
    int index = -1;
    bool operator==(const Hit& o) const { return part == o.part && index == o.index; }
};

struct Show {
    Hit hover;
    int focus = -1;  // the controller's: a slot, or a set's row (kSlots + its number)
    bool pad = false, sony = false, keys = false;  // its buttons shown; PlayStation's; as the keyboard's keys
    int picking = -1;  // the list of what fits is open for this slot
    int pickFocus = 0;
    uint32_t dropFits = 0;  // 3.0.11-beta.110: bit i - slot i takes the thing dragged (lit in gold)
    bool asked = false;     // 3.0.18-beta.117: the sign pressed - Yes or No?
    bool carried = false;   // 3.0.29-beta.73: a thing is dragged now
};
uint64_t keyOf(const Show& sh);

// 3.0.29-beta.55: what the controller's A, X, Y and B do now - its hints in the footer are told by the same
enum class Act : uint8_t { None, TakeOff, Fill, Change, Card, PutPick, Back, SetPut, SetKeep, SetClear, Close };
Act actOf(const Data& d, const Show& sh, padglyph::Button b);
struct PadHint {
    padglyph::Button button;
    const std::string* words;
};
std::vector<PadHint> padHints(const Data& d, const Show& sh, const Texts& t);

// 3.0.29-beta.73: the slot whose list of what fits is open after the left button's press at `hit`, -1 none. The mouse
// had no way to it: an empty slot lists now what goes there, as by the controller's A, and lets go of it when pressed
// once more; so does a press beside the list, but not the window's title. A double click's `second` changes nothing
int listAfter(const Data& d, int open, const Hit& hit, bool second);

// 3.0.27-beta.86 (F210): what fits a slot, `count` things - its list shows kPicks of them, the first of these with
// `focus` chosen: that one in the middle, the list's ends apart
constexpr int kPicks = 8;
int firstPick(int count, int focus);

// Where all of it is, in the window's own pixels (uikit/equip_live's refit)
struct Layout : panel::Standing {
    panel::Box title, close, pickList;
    std::array<panel::Box, kSlots> slots;
    std::vector<panel::Box> picks;
    int firstPick = 0;  // the number of the thing in the first of them
    struct Button {
        Part part;
        int index;
        panel::Box box;
    };
    std::vector<Button> buttons;  // the middle's and the sets'
};
Hit hitTest(const Layout& L, float x, float y);
int iconSide(float scale);

}  // namespace uagfx::equipwin
