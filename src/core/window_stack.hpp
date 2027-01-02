#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace uagfx::winstack {

// 3.0.11-beta.108 (the concept «Концепция окон и инвентаря», stage 1; the owner 31.10: «окна одно поверх другого не
// появляются», answers 4-8 «ок»): the driver's windows in one stack - drawn bottom up, the mouse, the keys and the
// controller the top's first (they were each in an order of its own, the drawing's and the clicks' apart); a window
// opened or clicked in comes on top. No Windows here (win/window_stack).
enum class Win : uint8_t { Items, Stats, Skills, Equip, Shop, Npc, Reference, Storage, Trade, Menu,  // .115-.140
                           ItemCard, SkillCard,  // 3.0.11-beta.149
                           Ask,  // 3.0.11-beta.150
                           Message, Login,  // 3.0.11-beta.151
                           CharSelect,  // 3.0.11-beta.152
                           CharMake,  // 3.0.11-beta.153
                           Cart,  // 3.0.11-beta.154
                           Vending,  // 3.0.11-beta.156
                           Pick,  // 3.0.11-beta.157
                           PartySetup,  // 3.0.11-beta.158
                           Pet,  // 3.0.11-beta.159
                           Homun,  // 3.0.11-beta.160
                           Merc,  // 3.0.11-beta.161
                           Options,  // 3.0.11-beta.162
                           Social,  // 3.0.11-beta.163
                           Servers,  // 3.0.11-beta.164
                           Guild,  // 3.0.11-beta.165
                           MyShop,  // 3.0.11-beta.166
                           WhisperSetup,  // 3.0.11-beta.168
                           Macros,  // 3.0.11-beta.169
                           Tip,  // 3.0.11-beta.204
                           Emotes,  // 3.0.11-beta.205
                           Commands,  // 3.0.11-beta.206
                           ChatRoom,  // 3.0.11-beta.207
                           Room,  // 3.0.11-beta.208
                           Popup,  // 3.0.11-beta.211
                           Whispers,  // 3.0.11-beta.212
                           VendSetup,  // 3.0.16-beta.33
                           SlotCard,  // 3.0.18-beta.139: a slot's card in its own window
                           NextStep,  // 3.0.27-beta.89: «Что дальше»: the first question, the choice
                           Quests };  // 3.0.27-beta.92: «Квесты»
constexpr int kWins = 42;

class Stack {
public:
    // Each frame, each window: shown now - opened, it comes on top; closed, out. 3.0.29-beta.84: `back` - not the
    // player's opening, a change of map took it (MapChange, or a companion's the driver opens): where it was among the
    // others
    void see(Win w, bool shown, bool back = false);
    // Clicked in or dragged from: on top, when shown
    void raise(Win w);
    std::optional<Win> top() const;
    const std::vector<Win>& bottomUp() const { return order_; }
    std::vector<Win> topDown() const;
    // 3.0.27-beta.67: the windows over `w`, the top first - it is not pointed at where they lie; none over one not open
    std::vector<Win> above(Win w) const;
    // The gold edge (question 6): the top one of two or more shown
    bool marked(Win w) const;

private:
    std::vector<Win> order_;  // the shown ones, the bottom first
    std::vector<Win> all_;    // ... with the closed ones between them, where they were
};

// 3.0.29-beta.85 (found live): at a change of map the game drops its windows and makes those that were open anew. Ours,
// standing for them, went and came with them, each as just opened: a portal put them one over another in Win's order
// and moved those lying over one another apart. A window gone while the game's map start runs and there right after it
// is the one the player had
class MapChange {
public:
    // "right after": within so many frames or so long, whichever is later - a map's first pictures may come slowly
    static constexpr int kFrames = 10;
    static constexpr uint64_t kMs = 1000;
    // Each frame, before its windows: does the game's map start run in it
    void frame(bool starting, uint64_t nowMs);
    // ... then each window: shown in it. True: back as it was, not opened
    bool back(Win w, bool shown);
    bool waits(Win w) const { return gone_[size_t(w)]; }  // taken by the change, still to come
    // The bag and `beside` it: one of them still to come - not taken apart. A storage and a trade end with the map
    bool pairWaits(Win beside) const { return waits(Win::Items) || (beside == Win::Equip && waits(beside)); }

private:
    std::array<bool, size_t(kWins)> shown_{}, gone_{};
    bool starting_ = false;
    int frames_ = 0;  // since the start's end
    uint64_t ended_ = 0;
};

// 3.0.11-beta.109 (question 4 «ок»): where a window opening at `wanted` goes - there, inside the screen, when no open
// window shares more than 15 % of it; else beside the one sharing most: right of it, else left (`gap` apart, tops in
// line; at the screen's edge where that is nearer), while no more than such a sliver is shared there; else `step` down
// and right of it
struct Box {
    int x = 0, y = 0, w = 0, h = 0;
};
Box place(Box wanted, const std::vector<Box>& open, int screenW, int screenH, int gap, int step);
// 3.0.22-beta.40: (x, y) under one of `open` - the panels under a window show no grip or tip there
bool covers(const std::vector<Box>& open, int x, int y);

// 3.0.11-beta.111 (question 1: «два окна вплотную друг к другу как одно окно»): «Спорядження» and «Речі» open together
// stand side by side, tops in line, and move as one - the gear left of the bag where the screen has room, else right.
// 3.0.29-beta.52 (found live: «Склад» opened over a third of «Речі» - no room on either side of it, though the screen
// holds the two): the leader gives way as far as it takes, to the side where that is less
enum class Side : uint8_t { Left, Right };
struct Pair {
    Box leader, follower;
};
Side dockSide(Box bag, Box gear, int screenW);
Side opposite(Side s);
Pair docked(Box leader, Box follower, Side side, int screenW, int screenH);  // the follower `side` of the leader

// The two as one window, frame after frame: put side by side when one of them opens with the other there; the one
// dragged by its title leads, the other follows, both places kept once it is let go; Shift held while dragging - apart.
// Where it gave way to the other «Речі» stand till that one closes, then where they were (3.0.29-beta.52); no place
// taken for the other's sake is kept as the window's own (.53: the bag opened by the storage lost its own for good)
class Docking {
public:
    struct Now {
        Win partner = Win::Equip;        // the one that stands beside the bag with both open
        std::optional<Box> bag, beside;  // where they are; none: not open
        bool bagDragged = false, besideDragged = false;
        bool besideSized = false;        // its corner pulled: it stands still, the bag gives way
        bool apart = false;              // Shift
        bool opened = false;             // one of the two just now
    };
    struct Move {
        Win win;
        int x, y;
        bool keep;
    };
    std::vector<Move> frame(const Now& now, int screenW, int screenH);
    // The partner's side of the bag; none: each by itself
    std::optional<Side> side() const { return on_ ? std::optional<Side>(side_) : std::nullopt; }
    Win partner() const { return partner_; }

private:
    bool on_ = false;
    bool unsaved_ = false;  // moved during a drag, their places not kept yet
    Win partner_ = Win::Equip;
    Side side_ = Side::Left;
    std::optional<Box> home_;  // where the bag stood till it gave way
};

// 3.0.24-beta.56 (the owner's «давай», item 6: the keyboard concept's window switch - Ctrl+Tab the chat's channels):
// Alt+` - the open windows (top first) the bottom one to raise: each press another, all of them in turn; none with
// fewer than two
std::optional<Win> roundNext(const std::vector<Win>& shownTopDown);

}  // namespace uagfx::winstack
