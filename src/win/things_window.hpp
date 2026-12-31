#pragma once
#include <windows.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/hover_tip.hpp"
#include "core/item_actions.hpp"
#include "core/item_pick.hpp"
#include "core/item_state.hpp"
#include "core/item_window.hpp"
#include "core/pad_carry.hpp"
#include "core/stash_book.hpp"
#include "core/window_drag.hpp"
#include "win/game_item.hpp"
#include "win/game_wnd.hpp"
#include "win/item_grid_ui.hpp"
#include "win/placed_window.hpp"

namespace uagfx::win {

// A thing moved between the bag, the storage and the cart by our own packet (win/item_net), no more of it than fits
// where it goes. `ask`: of a stack our «Скільки штук» asks first
constexpr int kWhole = 0x7FFFFFFF;
struct Moved {
    bool done = false;       // sent, or asked how many
    const char* words = "";  // the log's
};
Moved moveThing(itemactions::Kind way, int place, int count, bool ask);

enum class ThingsPad : uint8_t { Up, Down, Left, Right, Take, Card, Carry, TabBack, TabOn, Close };

// 3.0.29-beta.52 (the audit 31.12, task 16): a window of things - «Речі», «Склад», «Візок»: the grid with its tabs and
// its search, a thing dragged out of it or used by a double click, several picked at once and moved one after another,
// its card, its keys, the controller's frame over the cells. The three of them had all this each by itself, and mended
// apart; what is a window's own is asked of it below. On the game's thread.
struct ThingsWindow : PlacedWindow {
    struct About {
        const char* name;     // its document's and the log's
        const char* turned;   // the log's words for its switch
        const char* hidden;   // ... and for the game's window behind it
        const char* tabLine;  // its tab in its file
        gamewnd::Known game;  // the game's window behind it, held hidden; its drop takes what is let go over it
        uint64_t readMs;      // its things are read as often, besides when they change
        std::optional<itemactions::Kind> takes;  // the bag's thing let go over it goes this way; none: the game's drop
        windrag::Kind drags;                     // its things, as the other windows are told of a drag
        std::optional<padcarry::From> carries;   // ... and as the controller takes them up
    };
    ThingsWindow(winstack::Win w, const Kept& kept, const About& a)
        : PlacedWindow(w, kept), about(a), behind_(a.game, a.hidden) {}

    void frame(HWND game, bool now, unsigned page, double k, int w, int h);
    void beforeGameDraw();  // just before the game draws its windows (win/windows_draw): its own one hidden
    bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
    bool key(UINT m, WPARAM wp);
    bool drop(int gameX, int gameY, uint32_t drag);  // the game's drag let go over it; false: not over it
    void pad(ThingsPad c);
    // The thing in the controller's frame, for carrying: its icon, the middle of its cell on the target; false: none
    bool padThing(padcarry::Thing& t, float& x, float& y, const panel::Picture*& icon, std::string& name) const;
    // Moved together: one after another, each whole, the worn ones left out; how many were not on their way yet
    int queue(itemactions::Kind way, const std::vector<int>& places, const char* how);

    const About& about;
    std::vector<itemwin::Item> items;
    std::vector<uint32_t> infos;  // each one's ITEM_INFO in the game (its card's); 0: the game has none such
    std::vector<int> shownItems;  // of `items`: those of the tab with the words searched for
    itemwin::Show show;
    itemwin::Layout layout;
    itempick::Picked picked;
    uint64_t readAt = 0;  // 0: read at the next frame

protected:
    ~ThingsWindow() = default;

    // What each window gives of its own
    virtual void readThings() = 0;                                 // `items` and `infos`, the footer's numbers
    virtual bool stale() const = 0;                                // something came or went since
    virtual std::optional<stashbook::Kind> keptAs() const = 0;     // in the book of all that is kept; none: unknown yet
    virtual itemwin::Texts words() const = 0;
    virtual bool lights(windrag::Kind dragged) const = 0;          // it takes that
    virtual std::optional<itemactions::Kind> way() const = 0;      // its picked ones' now; none: nothing is picked
    virtual std::optional<itemactions::Kind> wayOver(std::optional<winstack::Win> under) const = 0;  // let go there
    virtual std::string pickedWords(size_t n) const = 0;           // the footer's button for them
    virtual std::string footerWords() const { return {}; }         // ... with none picked
    virtual void footerPressed() {}
    virtual void use(int cell, const char* how);                   // a double click, the controller's A: sent its way
    virtual void closeIt();                                        // its ✕: the game's window's own
    virtual void opened() {}                                       // shown since this frame, its things read
    virtual void closed() {}                                       // ... not shown (each such frame)
    virtual void eachFrame(uint64_t) {}
    virtual void pointedAt(const itemwin::Item&) {}
    virtual void gameDraws() {}                                    // in beforeGameDraw
    virtual std::vector<uikit::itemgrid::ActV> acts() const { return {}; }  // its buttons under the grid
    virtual void act(int) {}
    virtual bool picksAll() const { return true; }                 // Ctrl+A is its
    virtual bool pressedOn(const itemwin::Item&, UINT) { return false; }  // the press is something else's; taken
    virtual void letGo(const itemwin::Item& it, std::optional<itemactions::Kind> way);  // out of a drag; no way: left

    // Common to them
    itemwin::Item itemOf(const gameitem::Thing& t) const;
    // The things as the server told them; the game's list gives what it tells of each (its card, its name by its cards)
    void readServer(const std::vector<itemstate::Item>& server, uint32_t gameList);
    itemwin::Texts tabWords() const;  // the tabs', the search's, the card's - the rest the window's own
    const itemwin::Item* shownAt(int cell) const;
    const itemwin::Item* atPlace(int place) const;
    std::vector<int> shownPlaces() const;
    void send(const itemwin::Item& it, itemactions::Kind way, const char* how);  // a stack asked how many of it
    int queuePicked(itemactions::Kind way, const char* how);

    unsigned codePage = 0;
    int hoverAct = -1;    // its button pointed at
    int padFocus = 0;
    bool padNow = false;  // played with the controller
    bool sorted = false;  // the shown by kind and name (the storage's «Упорядкувати»)

private:
    panel::Standing& stands() final { return layout; }
    uaui::Doc& doc() final { return grid_.doc; }
    void refit() final { grid_.refit(layout); }
    const panel::Picture* carried() final;
    std::string keptLines() const final;
    void keptLine(const std::string& line) final;

    void gone();
    void look(uint64_t now);  // what is pointed at, by the mouse or the controller
    itemwin::Hit hit(float x, float y) const;  // in its own pixels
    bool carrying(float x, float y);
    void released(float x, float y);
    void pressed(int cell, UINT m, float x, float y);
    bool card(int cell);

    itemwin::BarDrag bar_;
    windrag::Press press_;  // by the thing's place: the list is read anew under a drag
    int lastPlace_ = -1;    // the one clicked last: a double click is on the same thing, not on the same cell
    uint64_t lastClick_ = 0;
    HoverTip tip_;
    bool searchAll_ = false;  // Ctrl+A in the search
    uint64_t thingsKey_ = 0, shownKey_ = 0;
    gamewnd::Behind behind_;
    itemgridui::Ui grid_;
};

}  // namespace uagfx::win
