#pragma once
#include <windows.h>

#include <functional>

#include "core/card_place.hpp"
#include "win/card_drag.hpp"
#include "win/uaui.hpp"
// after win/uaui.hpp: it clears windowsx.h's macros of RmlUi's names before RmlUi's headers
#include "uikit/in_sight.hpp"
#include "uikit/ring.hpp"
#include "win/ui_sheet.hpp"
#include "win/window_shadow.hpp"

namespace uagfx::win::uilive {

// 3.0.18-beta.73 (docs/superpowers/plans/2026-11-10-uaui-big-six.md, F: input through the library): a window of the
// driver's as a live uaUI document - its markup laid out by RmlUi (flexbox), pointed at by RCSS, clicked by its data
// events; the part keeps its place, its drag (a press on its ground), the stack's order, its shadow and the blocker.
// Elements of class «ctl» are its controls; the pad walks the elements the `targets` selector picks (a gold ring on
// the element «#ring» of its markup).
class Window {
public:
    // Made once while uaUI is ready (false: not now)
    bool make(const char* name, const char* rml, const std::function<void(Rml::DataModelConstructor&)>& bind);
    bool made() const { return doc.made(); }
    // Each frame: shown at (x, y) when `on`; the pad's targets for the stack's window `kind`
    void frame(bool on, int x, int y, int kind, const char* targets);
    // 3.0.27-beta.81 (F195: «Please wait» one frame too high at every change of map): a window whose place hangs on its
    // own size - `place` is asked while it is shown, after it is laid out with this frame's words, for the top left of
    // a window w x h
    using Placing = std::function<cardplace::At(int w, int h)>;
    void frame(bool on, const Placing& place, int kind, const char* targets);
    // 3.0.27-beta.86 (F209, F212): after frame() - a window whose own pad handler walks its rows: the one it stands on
    // (`chosen` of the shown `rows`, -1 none) brought into its list's sight, `list` telling one list from another
    // (uikit::Follower). `ringed`: the pad's gold ring round it - its markup tells it by nothing else
    void follow(const char* rows, int chosen, const std::string& list, bool ringed = false);
    // From the part's draw: its place in the windows' stack, the stack's gold edge, the driver's shadow under it
    void draw(WindowShadow& shadow, FrameRecord& record, gpu::Renderer& renderer, float scale, float k);
    // A mouse message: 0 not over it, 1 taken, 2 taken - a press on its ground (the part starts its drag)
    int mouse(HWND game, UINT m, WPARAM wp, LPARAM lp);
    bool box(int& x, int& y, int& w, int& h) const { return shown && doc.box(x, y, w, h); }

    uaui::Doc doc;
    uisheet::NavSet nav;
    uikit::Ring ring_;  // 3.0.21-beta.9: the pad's ring as it was last set
    // 3.0.18-beta.92 (the owner: «не все окна перетаскиваются»): every live window moved by a press on its ground -
    // its shift from the place its part gives (kept while the game runs); a part with a drag of its own sets `ownDrag`
    CardDrag drag;
    bool ownDrag = false;
    bool shown = false;
    bool anywhere = false;  // 3.0.18-beta.78: set before make() - shown outside the world too (the login's boxes)

private:
    uikit::Follower follower_;
    bool up(bool on, int kind);  // shown or hidden, at its own size; false: not on the screen
    void put(int x, int y, int kind, const char* targets);
};

}  // namespace uagfx::win::uilive
