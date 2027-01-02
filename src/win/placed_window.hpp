#pragma once
#include <windows.h>

#include <cstdint>
#include <optional>
#include <string>

#include "core/window_drag.hpp"
#include "core/window_panel.hpp"
#include "core/window_place.hpp"
#include "core/window_stack.hpp"
#include "win/carry_icon.hpp"
#include "win/uaui.hpp"
#include "win/window_shadow.hpp"

namespace uagfx::win {

// 3.0.29-beta.52 (the audit 31.12, task 16): a window of ours whose place is the player's own - dragged by its title,
// docked to «Речі», sized by its corner, its place kept in a file. What «Речі», «Склад», «Візок» and five more had each
// by itself, word for word. Its State derives from it; what the windows' stack asks of such a window it asks here
// (PLACED in win/windows_table). A window that stands where its card opens is a LiveCard (win/live_card).
struct PlacedWindow {
    struct Kept {
        const char* log;            // its name in the log, and its document's: «storage»
        const char* file;           // its place, and what else it keeps there (core/layout)
        winplace::Place first;      // where it stands till the player moves it
        float (*words)(double k);   // its words' scale (core/ui_style), before its own size (its corner's)
    };
    PlacedWindow(winstack::Win w, const Kept& kept) : win(w), kept_(kept), own_(kept.first), now_(kept.first) {}

    // A frame of it, in this order. Its switch as it is now - `what` for the log when it changes:
    // «storage: [interface] storage»
    void turn(bool now, const char* what);
    // Up this frame? - `something` to show on a picture of w x h, `k` of its pixels a pixel of the game's. False:
    // hidden, the window's own document is its part's to hide
    bool open(bool something, HWND game, double k, int w, int h);
    // ... and, its document given this frame's words: laid out now, its boxes taken, put in its place, the game's mouse
    // kept from under it
    void settle();

    // A message of the mouse it may take - a button, the wheel, a move: its point on the target. False: another one,
    // or it is not shown
    bool at(HWND game, UINT m, LPARAM lp, float& x, float& y) const;
    // Its mouse, of the target's pixels: the title pressed; a move or a release while it is dragged by it
    void grab(float x, float y);
    bool dragged(UINT m, float x, float y);
    bool over(int gameX, int gameY);  // the game's point on its glass
    bool onGlass(float x, float y);   // ... the target's

    // What the windows' stack asks
    bool box(int& x, int& y, int& w, int& h);
    void moveTo(int x, int y, bool keep);  // `keep` false: for now only - it follows another, or gives way to it
    void draw(FrameRecord& record, gpu::Renderer& renderer);

    void keep();  // its file written: its place, keptLines()

    const winstack::Win win;
    bool on = false;                    // its switch
    bool shown = false, fresh = false;  // it has something to show; since this very frame
    bool moving = false;                // dragged by its title now
    // 3.0.29-beta.83: opened by the driver itself, not by the player (a companion's the game dropped at a change of
    // map): once shown it stands where it stood last, as it was among the windows open (windowstack::comesBack)
    bool back = false;
    float k = 0, scale = 1;             // the target's pixels a pixel of the game's; its own sizes' scale
    int targetW = 0, targetH = 0;

protected:
    ~PlacedWindow() = default;
    virtual panel::Standing& stands() = 0;  // its layout
    virtual uaui::Doc& doc() = 0;
    virtual void refit() = 0;  // RmlUi's boxes into its layout
    virtual const panel::Picture* carried() { return nullptr; }  // what is dragged out of it: its icon at the cursor
    virtual std::string keptLines() const { return {}; }         // the rest of its file, after its place
    virtual void keptLine(const std::string&) {}
    void stand();  // its layout made anew: in its place at once
    // The game's cursor over it, in its own pixels; false: elsewhere, or it is dragged by its title
    bool pointed(float& x, float& y);
    const char* name() const { return kept_.log; }
    bool tell() { return told_++ < kMostTold; }  // a line of the log about what is done in it: so many a game

private:
    static constexpr int kMostTold = 40;
    void put(int x, int y);
    void letGo();
    void keepMouse(bool here);
    const Kept& kept_;
    winplace::Place own_, now_;  // in its file; where it stands (another when it gave way to a docked one)
    winplace::Anchor anchor_;
    // 3.0.29-beta.54: the player sizes it (its corner, Ctrl and the wheel) - where it stood and how large it was before
    struct Sizing {
        winplace::Place own, now;
        panel::Standing was;
    };
    std::optional<Sizing> sizing_;
    uint64_t size_ = 0;  // its own size as one number: another - it is being sized
    bool read_ = false;
    windrag::Press title_;
    float grabX_ = 0, grabY_ = 0;
    int told_ = 0;
    HWND game_ = nullptr;
    WindowShadow shadow_;
    carryicon::Carried carried_;
};

}  // namespace uagfx::win
