#pragma once
#include <cstdint>
#include <vector>

#include "core/key_binds.hpp"
#include "core/key_walk.hpp"

namespace uagfx::walkmode {

// 3.0.18-beta.208 (the keyboard concept https://claude.ai/artifact/SxvWxL5BM2tHtSWAvYPh9J, stage 2; the owner: «а что
// если мы специальный режим сделаем для ходьбы на клавиатуре?»): the walk mode. ` (Ё, the key left of 1, by its scan
// code: any layout) switches it with the chat line empty; while it is on and the chat closed the letters, digits and
// signs do not type, W A S D, the arrows and the numpad walk (its 7 9 1 3 diagonals, 5 stop), Enter opens the chat
// line and sends it, Esc closes it. Alt and Ctrl keys, F-keys, Esc, Insert stay the game's.

struct Key {
    unsigned vk = 0;
    unsigned scan = 0;      // WM_KEYDOWN's lParam bits 16-23: the same key in any layout
    bool extended = false;  // its bit 24: the arrows' and Home's own keys (the numpad's are not)
    bool down = true;       // false: let go
    bool ctrl = false, alt = false, shift = false;
    bool chatEmpty = true;  // the chat line holds no words
    bool repeat = false;    // 3.0.18-beta.215: lParam bit 30 - the key's auto repeat (the toggle: once a press)
    bool enterKept = false; // 3.0.26-beta.7: an NPC's or a new map's Enter (the chat's word) - no line opened
};

enum class Act : uint8_t {
    Pass,        // the game's (or the chat line's)
    Swallow,     // the mode's: the game sees neither the key nor its letter
    Toggle,      // the mode switched (its letter not typed)
    OpenChat,    // Enter: the chat line opened for typing (the Enter itself not the game's)
    Send,        // Enter while typing: the game sends the line, the mode walks again
    CancelChat,  // Esc while typing: the line cleared, the mode walks again
    Action,      // 3.0.18-beta.209: a quick action's key (Mode::action) - not typed
};

// 3.0.18-beta.209 (stage 3): the walk mode's quick actions - Space attack (the pad's one button: the target, else
// loot beside, else the nearest monster, else the NPC near), F pick up, R talk, C sit, Tab / Shift+Tab the next /
// the previous target, Q / E the camera turned, 1-9 the shown bar row's slots
// (3.0.27-beta.11, RO Classic+ idea 10: G / Shift+G the next / the previous friend - you, the party, the players)
enum class Do : uint8_t {
    None, Attack, Pickup, Talk, Sit, NextTarget, PrevTarget, CameraLeft, CameraRight, Slot, NextFriend, PrevFriend
};

// (3.0.24-beta.55: the toggle's key the player's - core/key_binds, ` by default)

// 3.0.18-beta.214 (R-CX44S5's log: «off (`)», «on by the settings», «off by the settings» within 0.3 s): the settings'
// [interface] walk_mode followed when its value changes - not the toggle's own writes read back (within kEchoMs of
// the last one), which once turned the mode back on and off again
class FileFollow {
public:
    static constexpr uint64_t kEchoMs = 3000;
    void wrote(uint64_t now);               // the toggle wrote the file
    bool follow(bool value, uint64_t now);  // the file's value this frame: true - the mode is to be set to it

private:
    bool known_ = false, value_ = false, wrote_ = false;
    uint64_t wroteAt_ = 0;
};

class Mode {
public:
    bool on() const { return on_; }
    bool typing() const { return typing_; }
    uint8_t dirs() const;                   // keywalk::Dir bits the mode's keys hold
    void set(bool on);                      // from the settings: typing and the held keys end
    // 3.0.26-beta.12 (the MCP check 13.12: a thing's «[Name]» put into the chat's line by Shift+click - the next
    // letters walked): words put into the line (a thing, a name to whisper) open its typing as Enter does, the walk
    // stopped; true when it opened now (false: the mode off, or typing already)
    // 3.0.29-beta.59: by a press of the mouse into the line too (`click`) - a press back on the ground with nothing
    // typed ends that one (clickAway: true when it did); Enter's own goes on through the clicks that walk
    bool type(bool click = false);
    bool clickAway(bool lineEmpty);
    void lost() { held_.clear(); }          // the window lost the keys
    // 3.0.18-beta.215 (R-8KPDY9): the walking keys Windows no longer holds let go (their let go taken elsewhere);
    // true when one did
    bool verify(keywalk::KeyDown down);
    Act key(const Key& k);
    Do action() const { return action_; }  // the last Act::Action's
    // 3.0.24-beta.55 (item 12): the toggle's and the quick actions' keys the player's ([keys]; core/key_binds)
    void setBinds(const keybinds::Binds& b) { binds_ = b; }
    int slot() const { return slot_; }     // Do::Slot's: 0-8 in the shown row

private:
    struct Held {
        unsigned vk = 0, scan = 0;  // the key as pressed (its VK for Windows' state, its place for its let go)
        bool extended = false;
        uint8_t dir = 0;
    };
    bool on_ = false, typing_ = false, clicked_ = false;  // clicked_: the typing opened by a press into the line
    std::vector<Held> held_;  // 3.0.18-beta.215: the walking keys held (two keys one way: either keeps it)
    Do action_ = Do::None;
    int slot_ = 0;
    keybinds::Binds binds_;  // 3.0.24-beta.55
};

// The walk of a key in the mode: W A S D, the arrows (any), the numpad's 7 9 1 3 (not Home's own keys); kStop its 5;
// 0 none
constexpr uint8_t kStop = 0xFF;
uint8_t dirOfScan(unsigned scan, bool extended);
bool printable(unsigned vk);  // letters, digits, the numpad's digits and signs, Space, the OEM signs

}  // namespace uagfx::walkmode
