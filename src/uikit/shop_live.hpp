#pragma once
#include <string>
#include <vector>

#include "core/shop_window.hpp"
#include "uikit/window_bits.hpp"

namespace Rml {
class ElementDocument;
}

namespace uagfx::uikit::shop {

// 3.0.18-beta.99: the NPC's shop laid out by RmlUi - its head (the NPC's name, the map, ×), the tabs «Купити» /
// «Продати»; on the left the search and the list, a row a ware; on the right the cart, what it comes to, the confirm
// with its key, «Очистити» and a note; the footer's keys or the controller's buttons. refit() tells its core where
// each of them is.
struct TabV {
    Rml::String name;
    bool on = false, hot = false;
};
struct WareV {
    int ware = -1;
    Rml::String icon, name, count, mark, price, weight;  // `mark`: «→ 30», so many of it in the cart
    bool hot = false, framed = false, unknown = false;
};
struct LineV {
    int ware = -1;
    Rml::String icon, name, amount, sum;
    Rml::String over;  // the small part of it the pointer is on, as the markup calls it
    bool hot = false, framed = false, typed = false, caret = false;
};
struct TotalV {
    Rml::String label, value;
    bool warns = false, stops = false;  // in amber; in red
};
struct KeyV {
    Rml::String cap, words;
};
struct Model {
    float base = 12, side = 26;  // the window's scale in pixels as 12 of its own (its sizes in rem); an icon's pixels
    float listH = 0, cartH = 0;  // the list's and the cart's heights (rem): their rows
    Rml::String ground = "#00000000", title, place, query, hint, searchIcon;
    Rml::String wareWord, priceWord, weightWord, cartWord, amountWord, sumWord;
    Rml::String listWords, cartWords;  // in the list's place, in the cart's: nothing in it, and why
    Rml::String confirm, clear, etc, note;
    Rml::String over;  // the button the pointer is on, as the markup calls it
    int chosen = -1;   // 0: all of the search's words, the next letter in their place
    bool pad = false, typing = false, caret = false, ok = false, clearOn = false, told = false;  // `told`: the note
    ButtonV back, onward, start;  // LB and RB beside the tabs, Start on the confirm
    std::vector<TabV> tabs;
    std::vector<WareV> wares;
    std::vector<LineV> lines;
    BarV listBar, cartBar;
    std::vector<TotalV> totals;
    std::vector<KeyV> keys;
    std::vector<ButtonV> buttons;
};

const char* rml();
void bind(Rml::DataModelConstructor& c, Model& m);
void fill(Model& m, const shopwin::Data& d, const shopwin::Show& sh, const shopwin::Texts& t, float scale,
          const Sources& from);
bool refit(Rml::ElementDocument* doc, shopwin::Layout& L);

}  // namespace uagfx::uikit::shop
