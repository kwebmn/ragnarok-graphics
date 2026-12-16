#pragma once
#include <functional>
#include <string>
#include <vector>

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include "core/item_window.hpp"

namespace Rml {
class ElementDocument;
}

namespace uagfx::uikit::itemgrid {

// 3.0.18-beta.94 (the owner: «начинай нонстоп» - the windows with drag and drop live, docs/superpowers/plans/
// 2026-11-10-uaui-live-drag.md): the things' grid («Речі», «Склад», «Візок») laid out by RmlUi - the head, the tabs
// as a flex row, the search field, the cells wrapped eight a row, the footer - its words and looks from the model.
// After the layout refit() puts RmlUi's boxes into the window's core layout (glass, title, ×, tabs, search, grid,
// cells, footer, bar): its hit test, drops, flashes and the pad's places then fall where the cells are drawn.
// 3.0.24-beta.51 (the audit 28.11, S1): a button of the window's own under its grid (the storage's)
struct ActV {
    Rml::String name;
    bool on = false, hot = false;
};
struct TabV {
    Rml::String name, fresh;
    Rml::String icon;  // 3.0.24-beta.50 (the audit 28.11, item 6): its picture; the name a tip while pointed at
    bool on = false, hot = false;
};
struct CellV {
    int index = -1;            // of the shown, the scroll counted
    Rml::String hit = "grid";  // "cell" a thing's, "grid" an empty one
    Rml::String icon, count, refine, mark, markCls, fresh, star, rising, risingColour = "#00000000";
    Rml::String ele = "#00000000";  // 3.0.18-beta.144: its element's colour (clear: none) - a line
    bool picked = false;            // 3.0.18-beta.155: picked with Ctrl / Shift (a gold edge)
    bool hot = false, starOn = false;
    float op = 1, iconW = 0, iconH = 0, flash = 0, ring = 0, rise = 0;
};
struct Model {
    // 3.0.18-beta.100: the window's scale in pixels as 12 of its own (its sizes in rem: the text size and «Речі»'s
    // size settings as before the live layout)
    float base = 12;
    // 3.0.24-beta.50: the tabs' pictures (their sources, iw::Tab's order) - the window's own, given before fill()
    std::vector<Rml::String> tabIcons;
    std::vector<ActV> acts;  // 3.0.24-beta.51: its own buttons under the grid (none: no row), given by the window
    // 3.0.24-beta.48 (the audit 28.11, the owner's «сделать»): its own columns and rows - the window's, the grid's
    // widths and height in rem (a cell 4, the gap 0.6667)
    float bodyW = 44.6667f, gridW = 36.6667f, gridH = 22.6667f, gridInner = 37.5f;
    Rml::String ground = "#00000000", title, hotkey, query, hint, also, weightWord, weightText, zeny, tone = "green";
    bool closeHot = false, typing = false, caret = false, bar = true, dropping = false, scrollable = false, tip = false;
    float fill = 0, thumbTop = 0, thumbH = 0, tipX = 0, tipY = 0;
    Rml::String tip1, tip2, tip3, tip4, tip5, searchIcon;  // 3.0.25-beta.23: tip5 the refine chance
    Rml::String tip6, tip7;  // 3.0.27-beta.13 (RO Classic+ idea 18): the bonuses against the worn - better, worse
    // 3.0.24-beta.20: the keys' hint under the grid; the star's two drawn pictures (a word of the font has no ★ -
    // R-WP985Q): a starred thing's, and the one a pointed cell offers
    Rml::String keys, starIcon, starOnIcon;
    Rml::String pickedText;  // 3.0.18-beta.155: the footer's button for the picked ("" none)
    Rml::String tipColour = "#eef2f8";  // 3.0.18-beta.144: the tip's name - its element's colour, else its own
    std::vector<TabV> tabs;
    std::vector<CellV> cells;
};

const char* rml();
void bind(Rml::DataModelConstructor& c, Model& m);
// 3.0.18-beta.175 (R-6PYQQG: «Речі» said all its data again ~60 times a second while open - each use's 0.6 s flash
// another generation, the whole model to RmlUi): the names (as bind() binds them) of the variables that differ
std::vector<const char*> changed(const Model& was, const Model& now);
// A picture's source for <img> ("" none)
using Source = std::function<std::string(const panel::Picture*)>;
// The model from the window's things; `L` the window's layout (refit: the flashes found by their cells)
void fill(Model& m, const itemwin::Layout& L, const std::vector<itemwin::Item>& items, const std::vector<int>& shown,
          const itemwin::Show& sh, const itemwin::Texts& t, const Source& src);
// RmlUi's boxes into `L` (in its pixels, the document's top left at L.x, L.y); false - not laid out yet (L kept)
bool refit(Rml::ElementDocument* doc, itemwin::Layout& L);
// The tip beside the pointed cell, inside the window (its own size as laid out last); the cell's box in `L`
void placeTip(Rml::ElementDocument* doc, Model& m, const itemwin::Layout& L, int cell);

}  // namespace uagfx::uikit::itemgrid
