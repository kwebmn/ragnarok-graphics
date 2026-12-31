#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/window_list.hpp"
#include "win/game_memory.hpp"

// 3.0.29-beta.51 (the audit 31.12, task 16): the game's own windows - found where its window manager keeps them, told
// as their own buttons tell them, kept out of sight while ours stand for them. Each of ours had all of it of its own
// before: 36 ways to find one, 68 calls of a SendMsg, 27 holds. On the game's thread alone.
namespace uagfx::win::gamewnd {

constexpr uint32_t kManager = 0x727ED8;          // g_windowMgr
constexpr uint32_t kWindows = kManager + 0x38;   // the list of them all (core/window_list)
constexpr uint32_t kRect = 0x14, kShown = 0x38;  // a window's x, y, width and height; its shown flag
constexpr int kButton = 6;                       // what its button tells it, the button's id after it
constexpr int kOk = 0x76, kCancel = 0x77;        // ... of most: OK, a typed line's Enter too; the refusal
constexpr int kClose = 0x87;                     // ... its cross

// A window by where the manager keeps it, its class's table and that one's SendMsg and drop (0: any)
struct Known {
    uint32_t at = 0, cls = 0, send = 0, drop = 0;
    bool is(uint32_t window) const;  // of that class, of this build
    uint32_t now() const;            // 0: none, or another build's
    // The game's drag let go over it, at its x, y: its own drop does with it what it does; false: not there
    bool take(uint32_t drag, int x = 0, int y = 0) const;
};

// One the manager keeps no place of: looked for in its list
struct Listed {
    uint32_t cls = 0, send = 0;
    std::vector<uint32_t> all() const;  // the last opened last
    uint32_t now() const;               // the first of them, 0: none
};

// Every window of the game's in turn, the last opened last: f(window) - true: enough
template <class F>
void each(F&& f) {
    windowlist::each(kWindows, [](uint32_t at) { return read32(at); }, std::forward<F>(f));
}

// Those with a line to send: the chat's, a room's, each whisper's - and where each keeps its line's field; the chat's
// other field, the whisper's name
constexpr Known kChat{kManager + 0x84, 0x697D78, 0x45EF90}, kRoom{kManager + 0x104, 0x697E10, 0x460DD0};
constexpr Listed kWhispers{0x699BC8, 0x4869E0};
constexpr uint32_t kChatLineAt = 0x68, kChatNameAt = 0x6C, kRoomLineAt = 0x94, kWhisperLineAt = 0x84;
bool chatHasKeys();  // one of the chat's two

// A message to it by its own SendMsg, `sender` the control it comes from; what it answers, 0 without a window
int tell(uint32_t window, int msg, int a = 0, int b = 0, int c = 0, uint32_t sender = 0);
inline int press(uint32_t window, int id, int b = 0) { return tell(window, kButton, id, b); }
struct Rect {
    int32_t x = 0, y = 0, w = 0, h = 0;  // of the game's pixels
};
Rect rectOf(uint32_t window);
bool move(uint32_t window, int x, int y);  // by its class's own; false: no window

// A line into the game's chat in `colour` (0xBBGGRR): its own words, in its code page - `shown`: the chat brought up
// first, as the game does before some of them - or ours, UTF-8; and its own by their number (msgstringtable)
void chatLine(const char* words, int colour, bool shown = false);
void chatOurs(const std::string& words, int colour, unsigned codePage);
const char* message(int line);

// The manager's own: a window by its id - the one there is (0 none), made (or brought up), deleted; the field the keys
// go to, and another given them
uint32_t find(int id);
uint32_t make(int id);
bool remove(int id);
uint32_t focused();
void focus(uint32_t edit);
void unfocus();  // no field of the game's has the keys

// Its shown flag held at 0 while `ours` is up: the game neither draws it nor gives it the mouse; given back when ours
// goes off. `what`: the log's words, «pet: the game's pet window» (null: not told)
class Hidden {
public:
    void hold(uint32_t window, bool ours, const char* what);

private:
    uint32_t window_ = 0;
};

// ... the one a window of ours stands for in the world. Of each frame, and just before the game draws its windows
class Behind {
public:
    constexpr Behind(const Known& known, const char* what) : known_(known), what_(what) {}
    // It, hidden while `ours` is up and given back when not; 0: not open, or no world is shown
    uint32_t hold(bool ours);

private:
    Known known_;
    const char* what_;
    Hidden hidden_;
};

// Kept off the screen instead: its fields go on with the game's keys (a hidden window's do not). One the game opened
// off the screen by itself - it remembers where ours left the last - comes back to where it can be seen
class Away {
public:
    bool hold(uint32_t window, bool ours, const char* what);  // it is away now
    int x() const { return x_; }                              // where it stood

private:
    bool away_ = false;
    int32_t x_ = 0;
};

}  // namespace uagfx::win::gamewnd
