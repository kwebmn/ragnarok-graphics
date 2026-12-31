#include "win/ui_live.hpp"

#include <string>

#include "win/game_camera.hpp"
#include "win/window_stack.hpp"

namespace uagfx::win::uilive {

bool Window::make(const char* name, const char* rml, const std::function<void(Rml::DataModelConstructor&)>& bind) {
    if (doc.made()) return true;
    if (!(anywhere ? uaui::readyAnywhere() : uaui::ready())) return false;
    doc.window = true;
    doc.anywhere = anywhere;
    if (!doc.make(name, rml, bind)) return false;
    nav.ring = [this](const panel::Box* b) {
        // .152; .222: laid out at its size (its dp scale, no transform) - the boxes are its own pixels.
        // 3.0.21-beta.9 (R-MSAM96's log: a live window open cost 8 ms a frame): asked every frame (NavSet::at) - the
        // element's properties set only when the ring shows, hides or moves (uikit/ring); hidden anew each frame, it
        // had RmlUi lay the whole window out again each frame
        const float d = 3 * uaui::dp() * (doc.zoomed() > 0 ? doc.zoomed() : 1);
        ring_.place(doc.byId("ring"), b, d);
    };
    return true;
}

bool Window::up(bool on, int kind) {
    shown = on && doc.made() && (anywhere ? uaui::readyAnywhere() : uaui::ready());
    if (!shown) nav.gone(), follower_.gone();
    if (!doc.made()) return false;
    // 3.0.18-beta.152 (the owner: every window sized by its corner): its own size (win/window_stack)
    if (kind >= 0 && kind < winstack::kWins) doc.zoom(windowstack::sizeOf(winstack::Win(kind)));
    doc.show(shown);  // 3.0.27-beta.81: before its place is worked out - RmlUi knows a window's size only once it is up
    return shown;
}

void Window::frame(bool on, int x, int y, int kind, const char* targets) {
    if (up(on, kind)) put(x, y, kind, targets);
}

void Window::frame(bool on, const Placing& place, int kind, const char* targets) {
    if (!up(on, kind)) return;
    doc.layNow();
    int x = 0, y = 0, w = 0, h = 0;
    doc.box(x, y, w, h);
    const cardplace::At at = place(w, h);
    put(at.x, at.y, kind, targets);
}

void Window::put(int x, int y, int kind, const char* targets) {
    if (!ownDrag) {  // 3.0.18-beta.92: its own shift by the drag, inside the screen
        int bx = 0, by = 0, bw = 0, bh = 0, tw = 0, th = 0;
        uaui::targetSize(tw, th);
        if (!doc.box(bx, by, bw, bh)) bw = bh = 0;
        // 3.0.27-beta.82 (F198): sized by its corner, a window in the middle by its own size grew both ways
        if (kind >= 0 && kind < winstack::kWins && windowstack::pulled(winstack::Win(kind))) drag.keep(x, y);
        drag.apply(x, y, bw, bh, tw, th, uaui::targetScale(), 48 * uaui::dp());
    }
    doc.place(x, y);
    if (targets) nav.at(kind, doc.doc(), targets, x, y);
}

void Window::follow(const char* rows, int chosen, const std::string& list, bool ringed) {
    panel::Box at;
    bool stands = false;
    if (shown) {
        follower_.frame(*doc.doc(), rows, chosen, list);
        stands = ringed && uikit::placeOf(*doc.doc(), rows, chosen, at);
    } else {
        follower_.gone();
    }
    if (ringed && doc.made()) nav.ring(stands ? &at : nullptr);
}

void Window::draw(WindowShadow& shadow, FrameRecord& record, gpu::Renderer& renderer, float scale, float k) {
    if (!shown) return;
    doc.raise(10 + uaui::windowRank());
    doc.mark(uaui::windowMarked());
    int x = 0, y = 0, w = 0, h = 0;
    if (doc.box(x, y, w, h)) shadow.draw(record, renderer, x, y, w, h, 12 * uaui::dp(), scale, k);
}

int Window::mouse(HWND game, UINT m, WPARAM wp, LPARAM lp) {
    if (!shown) return 0;
    if (m == WM_LBUTTONUP) drag.end();
    bool control = false;
    if (!doc.pointer(game, m, wp, lp, control)) return 0;
    if (m == WM_LBUTTONDOWN && !control) {
        if (!ownDrag) {  // 3.0.18-beta.92: its ground pressed - the window follows the cursor
            int tw = 0, th = 0;
            uaui::targetSize(tw, th);
            float tx = 0, ty = 0;
            if (pointerInTarget(game, m, lp, uaui::targetScale(), tw, th, tx, ty, nullptr)) drag.begin(tx, ty);
        }
        return 2;
    }
    return 1;
}

}  // namespace uagfx::win::uilive
