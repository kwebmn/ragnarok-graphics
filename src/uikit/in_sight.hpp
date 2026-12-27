#pragma once
#include <RmlUi/Core.h>

#include <string>
#include <vector>

#include "core/pad_nav.hpp"

namespace uagfx::uikit {

// 3.0.27-beta.86 (F209, seen live 27.12: Prontera's guide, thirteen answers - after eleven presses of the arrow the
// twelfth was chosen and nowhere to be seen): a window's rows and buttons scroll in lists of their own, and what the
// pad or the keys choose in them has to be brought into sight.

// What a window tells its document (the model) in one picture is laid out at that picture's end: Follower and Opened,
// called after it, look once more in the next.

// The shown elements of `selector` that take a place, in the document's order (the hidden row a data-for copies:
// none of them)
std::vector<Rml::Element*> shownOf(Rml::Element& root, const char* selector);
// Their boxes from root's corner, each with the list it scrolls in and whether its middle is in the list's sight - the
// pad's targets (core/pad_nav), their numbers as shownOf's
std::vector<padnav::Target> targetsOf(Rml::Element& root, const char* selector);
// An element brought into the sight of the lists it stands in, by the least way; true: a list has moved
bool bringInSight(Rml::Element& e);

// Where the row number `chosen` of shownOf(root, rows) stands, from root's corner; false: there is none, or the wheel
// has taken it out of its list's sight
bool placeOf(Rml::Element& root, const char* rows, int chosen, panel::Box& out);

// A key's scroll of a box by `px`; false - it shows all it has, the key is another's
bool scrollBy(Rml::Element& box, float px);

// A list whose window tells what is chosen in it (an NPC's answers, a choice of things, the friends): the chosen row in
// sight when the choice moves, another list from its top - and else left where the wheel put it.
class Follower {
public:
    // Each picture, the document laid out: `chosen` a number among shownOf(root, rows), -1 none; `list` tells one list
    // from another (a menu's own words, a tab)
    void frame(Rml::Element& root, const char* rows, int chosen, const std::string& list);
    void gone();  // its window is not on the screen: the next time from the top

private:
    bool here_ = false, again_ = false;
    int chosen_ = -1;
    std::string list_;
};

// A part of a list opened under one of its rows (a person's menu), brought into the list's sight once
class Opened {
public:
    void frame(Rml::Element& root, const char* selector, int row);  // each picture: whose row it is open at, -1 none

private:
    int row_ = -1;
    bool again_ = false;
};

// The walk of the pad (or the arrows) over a window's controls, the gold ring on the one it stands on. Nothing is
// looked for till a press: a window pointed at with the mouse alone costs nothing here.
class Walk {
public:
    void step(Rml::Element& root, const char* selector, padnav::Dir d);  // the first press of all: the top left one
    // A: true - it stands on one, in sight now: click the middle of box(). On none before: the top left one, false
    bool press(Rml::Element& root, const char* selector);
    void look(Rml::Element& root, const char* selector);  // each picture: where the one it stands on is now
    void gone() { focus_ = -1; }                           // the window is closed: without a ring the next time
    const panel::Box* box() const;                         // the ring's; null - on none, or out of its list's sight
    int focus() const { return focus_; }

private:
    void take(Rml::Element& root, const char* selector);
    void show(Rml::Element& root, const char* selector);
    std::vector<padnav::Target> targets_;
    int focus_ = -1;
};

}  // namespace uagfx::uikit
