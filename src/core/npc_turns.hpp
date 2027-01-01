#pragma once
#include <cstdint>

// 3.0.29-beta.70 (R-9F5ZP6: «після ескейпу персонаж не хоче двигатись ... нічого не помагає тільки релог»): whose turn
// it is when two NPCs talk at once. The server holds one talk a player - while it waits for an answer the character
// takes no step and uses no thing - and the client has one window for the words of them all. A script that slept (the
// Blessing Master's, a second between its blessings) speaks and ends on top of the talk that waits; the game put that
// NPC's number on the window and its «Close» in the place of the waiting page's button. What was closed then was the
// talk already over, and the other waited till the next login or map. Here the talk that waits keeps its page and its
// button: the other's words are added to the page, the other's end is answered at once. And a talk left with no window
// to answer it in is closed: as one dies the game takes the windows away and tells the server nothing - raised on the
// spot, one stood still for good.
namespace uagfx::npcturns {

// What the server waits for: a button under the words, a row of the menu, a number, a line of text
enum class Wait : uint8_t { None, Next, Menu, Number, Line, Close };

// What is done with a packet of a talk before the game reads it
struct Turn {
    bool hidden = false;  // the game is not to see it
    bool aside = false;   // words beside the talk that waits: its page is not cleared for them
    uint32_t as = 0;      // the NPC written into the packet in place of its own, 0: as it came
    uint32_t closed = 0;  // the server is told the talk with this one is closed, 0: with none
};

// `held`: the window in which what waits is answered is open; `page`: the window of the words is
class Turns {
public:
    Turn words(uint32_t npc, bool held, bool page);
    void waits(Wait what, uint32_t npc);           // the server waits for `npc` from now on, whoever it waited for
    Turn ends(uint32_t npc, bool held, bool page);  // its script is over, or goes on once the words are closed
    void answered(uint32_t npc);                   // the game told the server the answer
    // Each frame; the NPC whose talk is to be closed: it waits, and the window to answer it in is gone
    uint32_t lost(bool held, uint64_t nowMs);
    void forget() { *this = Turns(); }  // a map entered, a character's login: the server starts anew

    Wait wait() const { return wait_; }
    uint32_t npc() const { return npc_; }  // who waits, 0 nobody

private:
    Wait wait_ = Wait::None;
    uint32_t npc_ = 0;
    bool borrowed_ = false;  // the window of the words came with another's words alone: the one who waits has none
    uint64_t goneAt_ = 0;    // its window first seen gone, 0: it is there
};
constexpr uint64_t kGoneMs = 500;  // an answer leaves within a frame or two of its window

}  // namespace uagfx::npcturns
