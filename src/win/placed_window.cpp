#include "win/placed_window.hpp"

#include <cmath>

#include "core/layout.hpp"
#include "pad/win/game_window.hpp"
#include "win/game_camera.hpp"
#include "win/held_button.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/window_input.hpp"
#include "win/window_stack.hpp"
#include "win/windows_table.hpp"

namespace uagfx::win {

void PlacedWindow::turn(bool now, const char* what) {
    if (now == on) return;
    on = now;
    LOG_INFO("%s = %d", what, now ? 1 : 0);
}

bool PlacedWindow::open(bool something, HWND game, double pixels, int w, int h) {
    const bool was = shown;
    shown = something && game && pixels > 0 && w > 0 && h > 0;
    fresh = shown && !was;
    if (!shown) {
        if (was) keepMouse(false);
        if (sizing_) sizing_.reset(), keep();
        moving = false;
        return false;
    }
    game_ = game, k = float(pixels), targetW = w, targetH = h;
    scale = kept_.words(pixels) * windowstack::sizeOf(win);
    if (!read_) {
        read_ = true;
        std::string text;
        if (readTextFile(layout::join(gameDir(), kept_.file), text))
            winplace::eachLine(text, [this](const std::string& line) {
                if (!own_.read(line)) keptLine(line);
            });
    }
    if (fresh) now_ = own_, anchor_.forget();
    if (moving && windrag::lost(title_, buttonHeld(), GetTickCount64())) letGo();
    const uint64_t size = windowstack::sizeStamp(win);
    if (size != size_) {
        if (!fresh && !sizing_) sizing_ = Sizing{own_, now_, stands()};
        size_ = size;
    } else if (sizing_ && !windowstack::pulled(win)) {
        sizing_.reset();
        keep();
    }
    return true;
}

// ... its top left corner still where it was, the player sizing it: its share of the room left free is another then
void PlacedWindow::stand() {
    panel::Standing& s = stands();
    if (fresh) anchor_.forget();  // its height is its core's guess till the document is laid out
    if (sizing_) {
        own_ = sizing_->own.sized(sizing_->was, s, targetW, targetH);
        now_ = sizing_->now.sized(sizing_->was, s, targetW, targetH);
        anchor_.forget();
    }
    anchor_.stand(now_, s, targetW, targetH);
}

void PlacedWindow::settle() {
    doc().layNow();
    refit();
    stand();
    put(stands().x, stands().y);
}

void PlacedWindow::put(int x, int y) {
    panel::Standing& s = stands();
    s.x = x, s.y = y;
    doc().place(x, y);
    keepMouse(true);
}

void PlacedWindow::keep() {
    const std::string path = layout::join(gameDir(), kept_.file);
    if (!writeFileAtomic(path, own_.line() + keptLines()))
        LOG_INFO("%s: %s cannot be written", kept_.log, path.c_str());
}

bool PlacedWindow::at(HWND game, UINT m, LPARAM lp, float& x, float& y) const {
    return shown && (mouseButton(m) || m == WM_MOUSEWHEEL || m == WM_MOUSEMOVE) &&
           pointerInTarget(game, m, lp, k, targetW, targetH, x, y);
}

bool PlacedWindow::pointed(float& x, float& y) {
    int cx = 0, cy = 0;
    if (moving || !windowstack::cursorIn(win, cx, cy)) return false;
    x = float(cx) * k - float(stands().x), y = float(cy) * k - float(stands().y);
    return true;
}

void PlacedWindow::grab(float x, float y) {
    moving = true;
    windrag::pressed(title_, 0, x, y);
    grabX_ = x - float(stands().x), grabY_ = y - float(stands().y);
}

bool PlacedWindow::dragged(UINT m, float x, float y) {
    if (!moving || (m != WM_MOUSEMOVE && m != WM_LBUTTONUP)) return false;
    now_.from(int(std::lround(x - grabX_)), int(std::lround(y - grabY_)), stands(), targetW, targetH);
    anchor_.forget();
    if (m == WM_LBUTTONUP) letGo();
    return true;
}

void PlacedWindow::letGo() {
    moving = false;
    windrag::released(title_);
    own_ = now_;
    keep();
}

bool PlacedWindow::onGlass(float x, float y) {
    const panel::Standing& s = stands();
    return shown && s.glass.contains(x - float(s.x), y - float(s.y));
}

bool PlacedWindow::over(int gameX, int gameY) { return onGlass(float(gameX) * k, float(gameY) * k); }

bool PlacedWindow::box(int& x, int& y, int& w, int& h) {
    if (!shown) return false;
    const panel::Standing& s = stands();
    x = s.x, y = s.y, w = s.w, h = s.h;
    return true;
}

void PlacedWindow::moveTo(int x, int y, bool forGood) {
    if (!shown) return;
    now_.from(x, y, stands(), targetW, targetH);
    anchor_.forget();
    put(x, y);
    if (!forGood) return;
    own_ = now_;
    keep();
}

// The game's own mouse kept from its glass
void PlacedWindow::keepMouse(bool here) {
    const uapad::gamewindow::Blocker blocker = windowstable::of(win).blocker;
    RECT client{};
    if (!here || !GetClientRect(game_, &client)) {
        uapad::gamewindow::setBlocked(blocker, nullptr, nullptr, false);
        return;
    }
    const panel::Standing& s = stands();
    const RECT r = clientBox(client, targetW, targetH, float(s.x) + s.glass.x, float(s.y) + s.glass.y, s.glass.w,
                             s.glass.h);
    uapad::gamewindow::setBlocked(blocker, game_, &r, false);
}

void PlacedWindow::draw(FrameRecord& record, gpu::Renderer& renderer) {
    uaui::Doc& d = doc();
    d.raise(10 + uaui::windowRank());  // at its place in the windows' stack
    d.mark(uaui::windowMarked());
    if (!shown || !d.shown()) return;
    int cursor = -1, cx = 0, cy = 0;  // the shadow under the game's own cursor
    const bool known = readGameCursor(cx, cy);
    if (known) cursor = panel::cursorDraw(record, float(cx), float(cy));
    const panel::Standing& s = stands();
    shadow_.draw(record, renderer, s.x + int(s.glass.x), s.y + int(s.glass.y), int(s.glass.w), int(s.glass.h),
                 12 * scale, scale, k);
    if (known) carried_.show(carried(), cx, cy, k);
    if (cursor >= 0) record.moveLastBefore(record.commands().size() - size_t(cursor) - 1, size_t(cursor));
}

}  // namespace uagfx::win
