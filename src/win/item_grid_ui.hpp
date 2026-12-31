#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "core/item_window.hpp"
#include "uikit/item_grid_live.hpp"
#include "win/uaui.hpp"

namespace uagfx::win::itemgridui {

// 3.0.18-beta.27 (docs/superpowers/plans/2026-11-09-uaui-migration.md, stage 5 - by hand): the things' grid window
// («Речі», «Склад», the cart - core itemwin's) in RmlUi's markup: its glass, the title and ×, the tabs and the lit
// one's gold line, the search field (its icon, the caret), the cells (the icon, the count's and the refine's plates,
// «нове»), the scroll's thumb, the footer (the weight's bar, its fill by the tone), the drop's light, the uses'
// flashes, the tip, the words where core itemwin places them. Drawn only (passive): the window's clicks, drags, wheel
// and keys stay its own. One per window, on the game's thread.
// 3.0.18-beta.94 (docs/superpowers/plans/2026-11-10-uaui-live-drag.md): live - laid out by RmlUi (uikit/item_grid_live:
// the head, the tabs' flex row, the search, the cells wrapped eight a row, the footer, the tip beside the pointed
// cell); refit() puts its boxes into the window's layout each frame, so the window's own clicks, drags, drops, wheel,
// keys and the pad find the cells where they are drawn.
struct Ui {
    // Shown with these things when uaUI is ready and `on`; false: not. `things`: a key of the shown ones (core/
    // item_window keyOf) - 3.0.29-beta.52: with the words', the layout's and the buttons' it tells whether anything is
    // to be said anew, each window counted that by itself, and each left something out
    bool frame(const char* name, bool on, uint64_t things, const itemwin::Layout& L,
               const std::vector<itemwin::Item>& items, const std::vector<int>& shown, const itemwin::Show& sh,
               const itemwin::Texts& t);
    // RmlUi's boxes (as laid out last) into the window's layout - its size, glass, tabs, search, cells, footer
    void refit(itemwin::Layout& L) const;
    // ... and, the boxes of this frame known: the tip beside the pointed cell, by its own size
    void tipAt(const itemwin::Layout& L, const itemwin::Show& sh);
    uaui::Doc doc;
    uikit::itemgrid::Model model;
    std::vector<uikit::itemgrid::ActV> acts;  // 3.0.24-beta.51: the window's own buttons (the storage's), said anew
    uint64_t said = 0;
    std::map<std::string, panel::Picture> made;
    std::map<std::string, std::string> sources;
};

}  // namespace uagfx::win::itemgridui
