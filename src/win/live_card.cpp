#include "win/live_card.hpp"

#include <algorithm>

#include "core/ui_style.hpp"
#include "pad/win/game_window.hpp"
#include "win/log.hpp"
#include "win/ui_sheet.hpp"
#include "win/window_input.hpp"
#include "win/windows_table.hpp"

namespace uagfx::win {

void LiveCard::turn(bool now, const char* what) {
    if (now == on) return;
    on = now;
    LOG_INFO("%s = %d", what, now ? 1 : 0);
}

bool LiveCard::make(const char* name, const char* rml, const std::function<void(Rml::DataModelConstructor&)>& bind) {
    return live.make(name, rml, [&](Rml::DataModelConstructor& m) {
        m.Bind("ground", &ground);
        bind(m);
    });
}

bool LiveCard::open(bool something, HWND game, double pixels, int w, int h) {
    const bool was = shown;
    shown = something && game && pixels > 0 && w > 0 && h > 0;
    fresh = shown && !was;
    if (!shown) {
        if (was) keepMouse(false);
        live.frame(false, 0, 0, int(win), nullptr);
        if (beside) beside->frame(false, 0, 0, int(win), nullptr);
        return false;
    }
    game_ = game, k = float(pixels), scale = uistyle::readingScale(pixels), targetW = w, targetH = h;
    const uint32_t colour = 0x10141C;
    const bool other = uikit::put(live.doc, "ground", ground,
                                  uisheet::Sheet::ground(colour, uistyle::window(), uitheme::groupOf(live.doc.name)));
    if (other && beside) beside->doc.dirty("ground");
    return true;
}

void LiveCard::put(const uilive::Window::Placing& place, const char* targets) {
    live.frame(true, place, int(win), targets);
    keepMouse(true);
}

void LiveCard::putBeside(bool something, const uilive::Window::Placing& place) {
    beside->ownDrag = true;  // moved with the first
    beside->frame(something && live.shown, place, int(win), nullptr);
    keepMouse(true);
}

void LiveCard::draw(FrameRecord& record, gpu::Renderer& renderer) {
    live.draw(shadow, record, renderer, scale, k);
    if (beside) beside->draw(besideShadow_, record, renderer, scale, k);
}

// The game's own mouse kept from the window's box (from one round both, when there are two)
void LiveCard::keepMouse(bool here) {
    const uapad::Blocker blocker = windowstable::of(win).blocker;
    int x = 0, y = 0, w = 0, h = 0;
    RECT client{};
    if (!here || !live.box(x, y, w, h) || !GetClientRect(game_, &client)) {
        uapad::gamewindow::setBlocked(blocker, nullptr, nullptr, false);
        return;
    }
    if (int x2 = 0, y2 = 0, w2 = 0, h2 = 0; beside && beside->box(x2, y2, w2, h2)) {
        const int right = std::max(x + w, x2 + w2), foot = std::max(y + h, y2 + h2);
        x = std::min(x, x2), y = std::min(y, y2), w = right - x, h = foot - y;
    }
    const RECT r = clientBox(client, targetW, targetH, float(x), float(y), float(w), float(h));
    uapad::gamewindow::setBlocked(blocker, game_, &r, false);
}

bool LiveCard::mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
    int took = live.mouse(game, m, wp, lp);
    if (!took && beside) {
        took = beside->mouse(game, m, wp, lp);
        float px = 0, py = 0;
        if (took == 2 && pointerInTarget(game, m, lp, k, targetW, targetH, px, py, nullptr)) live.drag.begin(px, py);
    }
    if (!took) return false;
    result = 0;
    return true;
}

}  // namespace uagfx::win
