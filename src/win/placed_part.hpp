#pragma once
#include <cstdint>

#include "core/hash64.hpp"
#include "core/ui_style.hpp"
#include "win/live_part.hpp"
#include "win/placed_window.hpp"
#include "win/real_ddraw.hpp"

namespace uagfx::win {

// 3.0.29-beta.53 (the audit 31.12, task 16): a placed window that is one live document, its parts laid out by a core of
// its own - «Характеристики», «Обмін», «Спорядження», «Навички», the shop. `Markup`, `Bind`, `Refit`: its module's in
// uikit - its markup, its model's, RmlUi's boxes into the core's layout. A frame of it, once it is open(): lay(), what
// is pointed at, give()
template <class Model, class Layout, const char* (*Markup)(), void (*Bind)(Rml::DataModelConstructor&, Model&),
          bool (*Refit)(Rml::ElementDocument*, Layout&)>
struct PlacedPart : PlacedWindow {
    using PlacedWindow::PlacedWindow;

    LivePart<Model> live;
    Layout layout;  // as it is on the screen

protected:
    ~PlacedPart() = default;

    // Laid out by its core of all that `key` counts: made anew when that is another, with the boxes on the screen now
    // where they are known
    template <class Make>
    void lay(uint64_t key, const Make& make) {
        const bool changed = another(laid_, key);
        if (!fresh && !changed) return;
        made = make();
        refit();
        stand();
    }
    // Its document given what `key` counts, when that is another; laid out now, its boxes taken, put in its place
    template <class Fill>
    void give(uint64_t key, const Fill& fill) {
        if (another(given_, key)) ++times_;
        live.frame(name(), true, layout.x, layout.y, times_, Markup(), Bind, [this, &fill](Model& m) {
            m.ground = live.ground();
            fill(m);
        });
        settle();
    }
    void hide() { live.doc.show(false); }

    Layout made;  // as its core made it: a module's refit may only move its boxes, so each begins from this

private:
    // ... besides what every window of ours is drawn from: its scale, the player's language, the style
    bool another(uint64_t& was, uint64_t key) const {
        const uint64_t now = Key64().all(key, scale, int(language()), uistyle::generation()).value();
        const bool changed = now != was;
        was = now;
        return changed;
    }
    panel::Standing& stands() final { return layout; }
    uaui::Doc& doc() final { return live.doc; }
    void refit() final {
        layout = made;
        Refit(live.doc.doc(), layout);
    }

    uint64_t laid_ = 0, given_ = 0;
    int times_ = 0;
};

}  // namespace uagfx::win
