#pragma once
#include <windows.h>

#include <functional>

#include "core/card_place.hpp"
#include "core/window_stack.hpp"
#include "win/ui_live.hpp"
#include "win/window_shadow.hpp"
// after win/uaui.hpp (win/ui_live): it clears windowsx.h's macros of RmlUi's names
#include "uikit/model.hpp"

namespace uagfx::win {

// 3.0.29-beta.51 (the audit 31.12, task 16): a window of ours that is one live document (win/ui_live), as a rule
// standing for a window of the game's (win/game_wnd). What sixteen of them had each by itself, word for word: its
// switch in the log, its scale and ground, its place by its own size, the place the game's mouse is kept from, its
// shadow, its mouse. A window's State derives from it; all the windows' stack asks of such a window it asks here
// (CARD in win/windows_table).
struct LiveCard {
    explicit LiveCard(winstack::Win w) : win(w) {}

    // A frame of it, in this order. Its switch as it is now - `what` for the log when it changes:
    // «pet: [interface] pet»
    void turn(bool now, const char* what);
    // Its document, made once uaUI is ready - asked for while it is hidden too: its first opening costs no jerk
    bool make(const char* name, const char* rml, const std::function<void(Rml::DataModelConstructor&)>& bind);
    // Up this frame? - `something` to show on a picture of w x h, `k` of its pixels a pixel of the game's. False:
    // hidden, and nothing more of it to do in this frame
    bool open(bool something, HWND game, double k, int w, int h);
    // ... and, its model filled: where it stands by its own size, the controls the pad walks, the game's mouse kept
    // from under it
    void put(const uilive::Window::Placing& place, const char* targets = nullptr);
    // ... and after it the document that goes with it (`beside`), while there is something to show in that
    void putBeside(bool something, const uilive::Window::Placing& place);

    // What the windows' stack asks
    bool box(int& x, int& y, int& w, int& h) const { return shown && live.box(x, y, w, h); }
    void draw(FrameRecord& record, gpu::Renderer& renderer);
    bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);

    const winstack::Win win;
    uilive::Window live;
    WindowShadow shadow;
    bool on = false;                    // its switch
    bool shown = false, fresh = false;  // it has something to show; since this very frame
    float k = 0, scale = 1;             // the target's pixels a pixel of the game's; its words' scale
    int targetW = 0, targetH = 0;
    Rml::String ground = "#10141cf0";
    // A second document of the same card, its State's own, made by it: an NPC's answers beside its words. Drawn over
    // the first; the game's mouse kept from under both; a press on its ground moves the card
    uilive::Window* beside = nullptr;

private:
    void keepMouse(bool here);
    HWND game_ = nullptr;
    WindowShadow besideShadow_;
};

}  // namespace uagfx::win
