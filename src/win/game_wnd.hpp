#pragma once
#include <cstdint>
#include <string>

// 3.0.29-beta.51 (the audit 31.12, task 16): the game's own windows - found where its window manager keeps them, told
// as their own buttons tell them, kept out of sight while ours stand for them. Each of ours had all of it of its own
// before: 36 ways to find one, 68 calls of a SendMsg, 27 holds. On the game's thread alone.
namespace uagfx::win::gamewnd {

constexpr uint32_t kManager = 0x727ED8;          // g_windowMgr
constexpr uint32_t kRect = 0x14, kShown = 0x38;  // a window's x, y, width and height; its shown flag
constexpr int kButton = 6;                       // what its button tells it, the button's id after it

// A window by where the manager keeps it, its class's table and that one's SendMsg and drop (0: any)
struct Known {
    uint32_t at = 0, cls = 0, send = 0, drop = 0;
    uint32_t now() const;  // 0: none, or another build's
    // The game's drag let go over it, at its x, y: its own drop does with it what it does; false: not there
    bool take(uint32_t drag, int x = 0, int y = 0) const;
};

// The chat's (its line's field at +0x68, the whisper's name at +0x6C)
constexpr Known kChat{kManager + 0x84, 0x697D78, 0x45EF90};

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

// Kept off the screen instead: its fields go on with the game's keys (a hidden window's do not)
class Away {
public:
    void hold(uint32_t window, bool ours, const char* what);

private:
    bool away_ = false;
    int32_t x_ = 0;
};

}  // namespace uagfx::win::gamewnd
