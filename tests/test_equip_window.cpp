// «Спорядження» (core/equip_window): where a thing is worn and what goes into a slot, the controller's steps and
// buttons, what lies under the pointer
#include <string>
#include <vector>

#include "core/equip_window.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::equipwin;

namespace {

using B = padglyph::Button;

Data wearing(int slot, int id) {
    Data d;
    d.slots[slot].index = 3;
    d.slots[slot].id = id;
    return d;
}

Show at(int focus) {
    Show sh;
    sh.focus = focus;
    return sh;
}

// The hints as words: «A take off · B close»
std::string hints(const Data& d, const Show& sh) {
    Texts t;
    t.off = "take off", t.put = "put on", t.change = "change", t.card = "card", t.close = "close", t.back = "back";
    t.setPut = "put the set on", t.setKeep = "keep", t.setClear = "clear";
    std::string said;
    for (const PadHint& h : padHints(d, sh, t)) {
        const char* name = h.button == B::A ? "A " : h.button == B::X ? "X " : h.button == B::Y ? "Y " : "B ";
        said += (said.empty() ? "" : ", ") + std::string(name) + *h.words;
    }
    return said;
}

}  // namespace

TEST(equip_window_slots_by_where_a_thing_is_worn) {
    CHECK(slotsOf(0x0022) == std::vector<int>({Weapon, Shield}));            // two hands
    CHECK(slotsOf(0x0301) == std::vector<int>({HeadTop, HeadMid, HeadLow}));  // a whole head's
    CHECK(slotsOf(0x0088) == std::vector<int>({AccL, AccR}));                 // either hand's ring
    CHECK(fits(0x0088, AccR) && fits(0x0022, Shield));
    CHECK(!fits(0x0010, Shoes) && fits(0x8000, Ammo));
    CHECK(!fits(0x0010, -1) && !fits(0x0010, kSlots));
}

// Each thing worn in all of its slots, the first of them its own - the rest only say who has them
TEST(equip_window_each_slot_a_worn_thing_fills) {
    struct Thing {
        int id;
        uint32_t worn;
    };
    std::string said;
    eachSlot(std::vector<Thing>{{1705, 0x22}, {2607, 0x08}, {1750, 0x8000}}, [&](int slot, const Thing& t, bool first) {
        said += std::to_string(slot) + ':' + std::to_string(t.id) + (first ? " " : "* ");
    });
    CHECK_EQ(said, std::to_string(Weapon) + ":1705 " + std::to_string(Shield) + ":1705* " + std::to_string(AccL) +
                       ":2607 " + std::to_string(Ammo) + ":1750 ");
}

// 3.0.29-beta.55: a ring chosen for the left slot went to the right one when that was free - the server was told both
TEST(equip_window_a_thing_goes_into_the_slot_it_was_chosen_for) {
    CHECK_EQ(placeIn(0x0088, AccL), 0x0008u);
    CHECK_EQ(placeIn(0x0088, AccR), 0x0080u);
    CHECK_EQ(placeIn(0x0022, Shield), 0x0020u);  // an assassin's second hand
    CHECK_EQ(placeIn(0x8000, Ammo), 0x8000u);
    CHECK_EQ(placeIn(0x0010, Shoes), 0x0010u);   // not that slot's: where it goes
}

TEST(equip_window_what_the_sign_takes_off) {
    CHECK(mountOf(0) == Mount::None);
    for (const uint32_t cart : {0x08u, 0x80u, 0x100u, 0x200u, 0x400u}) CHECK(mountOf(cart) == Mount::Cart);
    CHECK(mountOf(0x10) == Mount::Falcon);
    CHECK(mountOf(0x20) == Mount::Peco);
    CHECK(mountOf(0x08 | 0x10) == Mount::Cart);  // the cart first, as the game's window
    CHECK(mountOf(0x01 | 0x40) == Mount::None);
}

// 3.0.18-beta.110: the controller's steps in the original's columns - down the left one, across to its row's twin
TEST(equip_window_pad_steps_in_the_originals_columns) {
    CHECK_EQ(padStep(HeadTop, 0, 1), int(HeadLow));
    CHECK_EQ(padStep(HeadLow, 0, 1), int(Weapon));
    CHECK_EQ(padStep(Weapon, 1, 0), int(Shield));
    CHECK_EQ(padStep(Shield, -1, 0), int(Weapon));
    CHECK_EQ(padStep(AccR, 0, 1), int(Ammo));
    CHECK_EQ(padStep(AccL, 0, 1), int(Ammo));
    CHECK_EQ(padStep(Ammo, 0, -1), int(AccR));
    CHECK_EQ(padStep(HeadTop, 0, -1), int(HeadTop));
    CHECK_EQ(padStep(HeadTop, -1, 0), int(HeadTop));
    CHECK_EQ(padStep(HeadMid, 1, 0), int(HeadMid));
}

// 3.0.18-beta.225 (the sets by the controller and the keys): down from the ammo into the sets' rows (kSlots + 0..2),
// up out of them back to it; the last row's down and the rows' sides stay
TEST(equip_window_pad_steps_into_the_sets) {
    CHECK_EQ(padStep(Ammo, 0, 1), kSlots);
    CHECK_EQ(padStep(kSlots, 0, -1), int(Ammo));
    CHECK_EQ(padStep(kSlots, 0, 1), kSlots + 1);
    CHECK_EQ(padStep(kSlots + 1, 0, -1), kSlots);
    CHECK_EQ(padStep(kSlots + kSetRows - 1, 0, 1), kSlots + kSetRows - 1);
    CHECK_EQ(padStep(kSlots + 1, 1, 0), kSlots + 1);
    CHECK_EQ(padStep(kSlots + 1, -1, 0), kSlots + 1);
}

// What a button does, and the hints in the footer: the same thing said once
TEST(equip_window_the_controllers_buttons_on_a_slot) {
    const Data d = wearing(Weapon, 1201);
    CHECK(actOf(d, at(Weapon), B::A) == Act::TakeOff);
    CHECK(actOf(d, at(Weapon), B::X) == Act::Change);
    CHECK(actOf(d, at(Weapon), B::Y) == Act::Card);
    CHECK_EQ(hints(d, at(Weapon)), std::string("A take off, X change, Y card, B close"));
    CHECK(actOf(d, at(Armor), B::A) == Act::Fill);
    CHECK(actOf(d, at(Armor), B::X) == Act::Fill);  // the same list
    CHECK(actOf(d, at(Armor), B::Y) == Act::None);
    CHECK_EQ(hints(d, at(Armor)), std::string("A put on, B close"));
    CHECK(actOf(d, at(-1), B::A) == Act::Fill);
}

TEST(equip_window_the_controllers_buttons_in_the_list) {
    Show sh = at(Armor);
    sh.picking = Armor;
    for (const int worn : {int(Weapon), int(Armor)}) {
        const Data d = wearing(worn, 1201);
        CHECK(actOf(d, sh, B::A) == Act::PutPick && actOf(d, sh, B::B) == Act::Back);
        CHECK(actOf(d, sh, B::X) == Act::None && actOf(d, sh, B::Y) == Act::None);
        CHECK_EQ(hints(d, sh), std::string("A put on, B back"));
    }
}

TEST(equip_window_the_controllers_buttons_on_a_set) {
    Data d;
    d.sets[1].kept = d.sets[2].kept = d.sets[2].worn = true;
    CHECK_EQ(hints(d, at(kSlots)), std::string("A keep, B close"));  // an empty one
    CHECK(actOf(d, at(kSlots), B::X) == Act::SetKeep && actOf(d, at(kSlots), B::Y) == Act::None);
    CHECK_EQ(hints(d, at(kSlots + 1)), std::string("A put the set on, X keep, Y clear, B close"));
    CHECK_EQ(hints(d, at(kSlots + 2)), std::string("X keep, Y clear, B close"));  // worn already
}

// The list of what fits lies over the character, its ◀ ▶ and its sign: a press on a row of it is that row's
TEST(equip_window_nothing_is_pressed_under_the_list) {
    Layout L;
    L.glass = {0, 0, 640, 480};
    L.title = {0, 0, 640, 46};
    L.close = {600, 10, 26, 26};
    L.slots[Weapon] = {16, 200, 228, 46};
    L.buttons = {{Part::TurnLeft, -1, {250, 290, 28, 28}}, {Part::Mount, -1, {306, 290, 28, 28}},
                 {Part::SetKeep, 2, {500, 440, 60, 22}}};
    CHECK((hitTest(L, 260, 300) == Hit{Part::TurnLeft, -1}));
    CHECK((hitTest(L, 320, 300) == Hit{Part::Mount, -1}));
    CHECK((hitTest(L, 510, 450) == Hit{Part::SetKeep, 2}));
    CHECK((hitTest(L, 30, 220) == Hit{Part::Slot, Weapon}));
    CHECK((hitTest(L, 300, 20) == Hit{Part::Title, -1}));
    CHECK((hitTest(L, 610, 20) == Hit{Part::Close, -1}));
    CHECK((hitTest(L, 300, 200) == Hit{Part::Body, -1}));
    CHECK((hitTest(L, 700, 200) == Hit{}));
    L.pickList = {244, 56, 152, 270};
    L.picks = {{250, 250, 140, 32}, {250, 284, 140, 32}};
    L.firstPick = 4;
    CHECK((hitTest(L, 260, 300) == Hit{Part::Pick, 5}));
    CHECK((hitTest(L, 320, 300) == Hit{Part::Pick, 5}));
    CHECK((hitTest(L, 320, 100) == Hit{Part::List, -1}));  // its title: nothing of what is under it
    CHECK((hitTest(L, 30, 220) == Hit{Part::Slot, Weapon}));
}

// 3.0.29-beta.73: an empty slot pressed by the mouse lists what goes there; the list is let go of by the same slot
// pressed once more, by a thing worn and by a press beside it
TEST(equip_window_the_mouse_opens_the_list_of_an_empty_slot) {
    const Data d = wearing(Weapon, 1201);
    const Hit ammo{Part::Slot, Ammo}, shoes{Part::Slot, Shoes}, weapon{Part::Slot, Weapon};
    CHECK_EQ(listAfter(d, -1, ammo, false), int(Ammo));
    CHECK_EQ(listAfter(d, Ammo, ammo, true), int(Ammo));  // a double click leaves it open
    CHECK_EQ(listAfter(d, -1, ammo, true), -1);           // ... and opens none of its own
    CHECK_EQ(listAfter(d, Ammo, ammo, false), -1);
    CHECK_EQ(listAfter(d, Ammo, shoes, false), int(Shoes));
    CHECK_EQ(listAfter(d, -1, weapon, false), -1);  // worn: a drag begins there
    CHECK_EQ(listAfter(d, Ammo, weapon, false), -1);
    CHECK_EQ(listAfter(d, Weapon, weapon, false), -1);  // the controller's «Change» of what is worn
    for (const Part stays : {Part::Pick, Part::List, Part::Title})
        CHECK_EQ(listAfter(d, Ammo, {stays, 0}, false), int(Ammo));
    for (const Part away : {Part::Body, Part::SetPut, Part::TurnLeft, Part::Close})
        CHECK_EQ(listAfter(d, Ammo, {away, 0}, false), -1);
    for (const Part none : {Part::Body, Part::Title, Part::SetKeep}) CHECK_EQ(listAfter(d, -1, {none, 0}, false), -1);
}

TEST(equip_window_the_list_goes_with_the_chosen) {
    CHECK_EQ(firstPick(3, 2), 0);
    CHECK_EQ(firstPick(kPicks, kPicks - 1), 0);
    CHECK_EQ(firstPick(12, 0), 0);
    CHECK_EQ(firstPick(12, 5), 1);
    CHECK_EQ(firstPick(12, 11), 4);
}
