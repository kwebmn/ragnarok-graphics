#pragma once
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <string>

#include "core/pad_glyphs.hpp"
#include "core/ui_style.hpp"
#include "core/window_panel.hpp"
#include "win/picture_draw.hpp"
#include "win/uaui.hpp"
#include "win/ui_sheet.hpp"
#include "uikit/window_bits.hpp"

namespace uagfx::win {

// 3.0.18-beta.95 (docs/superpowers/plans/2026-11-10-uaui-live-drag.md): a window with drag and drop drawn live - its
// markup and model from uikit (laid out by RmlUi, tested on the host), the window's own input on RmlUi's boxes (the
// module's refit into its core layout). Passive: the window keeps its mouse, keys, blocker and drag.
template <class Model>
struct LivePart {
    // Shown at (x, y) when uaUI is ready and `on`; `fill` when `generation` changed (the model then said again)
    bool frame(const char* name, bool on, int x, int y, int generation, const char* rml,
               const std::function<void(Rml::DataModelConstructor&, Model&)>& bind,
               const std::function<void(Model&)>& fill) {
        // 3.0.18-beta.106: a login screen's (doc.anywhere set before) is drawn outside the world too
        if (!(doc.anywhere ? uaui::readyAnywhere() : uaui::ready()) || !on) {
            doc.show(false);
            return false;
        }
        if (!doc.made()) {
            doc.passive = true;
            doc.window = true;
            if (!doc.make(name, rml, [&](Rml::DataModelConstructor& c) { bind(c, model); })) return false;
        }
        if (generation != gen) {
            gen = generation;
            fill(model);
            doc.dirtyAll();
        }
        doc.place(x, y);
        doc.show(true);
        return true;
    }
    void raise() {
        doc.raise(10 + uaui::windowRank());
        doc.mark(uaui::windowMarked());
    }
    bool shown() const { return doc.shown(); }
    std::string icon(const panel::Picture* p) {
        if (!p || p->width <= 0) return {};
        return uaui::picture(p, uaui::stamp(p), sources["i:" + std::to_string(uintptr_t(p))]);
    }
    // A picture of the driver's own (a controller's glyph) made once by `paint`, as uisheet::Sheet::made
    std::string made(const std::string& key, int w, int h, const std::function<void(panel::Picture&)>& paint) {
        auto it = drawn.find(key);
        if (it == drawn.end()) {
            panel::Picture p;
            p.width = std::max(1, w), p.height = std::max(1, h);
            p.px.assign(size_t(p.width) * size_t(p.height), 0u);
            paint(p);
            it = drawn.emplace(key, std::move(p)).first;
        }
        return uaui::picture(&it->second, uaui::stamp(&it->second), sources["m:" + key]);
    }
    // The controller's button `h` high, its width into `w`. 3.0.29-beta.55: the keyboard's keys, drawn while they drive
    // the window, are pictures of their own - one as wide as a button was shown as that button
    std::string badge(int button, float h, bool sony, float& w) {
        w = std::ceil(padglyph::widthOf(padglyph::Button(button), h));
        const int iw = std::max(1, int(w)), ih = std::max(1, int(h));
        const char* look = padglyph::keyCaps() ? "k" : sony ? "s" : "x";
        const std::string key = "pad" + std::to_string(button) + look + std::to_string(iw) + 'x' + std::to_string(ih);
        return made(key, iw, ih, [&](panel::Picture& p) { paintPadBadge(p, button, sony, h); });
    }
    uikit::Sources pictures(bool sony) {  // ... as its module asks for them
        return {[this](const panel::Picture* p) { return icon(p); },
                [this, sony](int button, float high, float& wide) { return badge(button, high, sony, wide); }};
    }
    // 3.0.24-beta.19: in its document's group's theme (made before `fill` is called)
    std::string ground() const {
        return uisheet::Sheet::ground(0x10141C, uistyle::window(), uitheme::groupOf(doc.name));
    }

    uaui::Doc doc;
    Model model;
    int gen = -1;
    std::map<std::string, std::string> sources;
    std::map<std::string, panel::Picture> drawn;
};

}  // namespace uagfx::win
