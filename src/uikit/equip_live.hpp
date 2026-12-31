#pragma once
#include <functional>
#include <string>
#include <vector>

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include "core/equip_window.hpp"

namespace Rml {
class ElementDocument;
}

namespace uagfx::uikit::equip {

// 3.0.18-beta.96 (docs/superpowers/plans/2026-11-10-uaui-live-drag.md): «Спорядження» laid out by RmlUi - five slots
// a column each side of the character (or of the list of what fits a slot), the ammo under the left one, the sets'
// rows, the footer (what the mouse does, or the controller's buttons). refit() takes its boxes into the core's layout.
struct SlotV {
    int index = -1;
    Rml::String icon, label, name;
    bool worn = false, spill = false, hot = false, focus = false, fits = false;
    float op = 1, iconW = 0, iconH = 0;
    std::vector<int> dots;  // a card slot each: 1 a card sits there
    // 3.0.18-beta.146, .148 (the owner: the later clients colour the name itself): its name in its element's colour
    bool element = false;
    Rml::String ele = "#00000000";
};
struct PickV {
    int index = -1;
    Rml::String icon, name;
    bool hot = false, focus = false;
    float iconW = 0, iconH = 0;
};
struct PadV {
    Rml::String glyph, words;
    float w = 0, h = 0;
};
// 3.0.18-beta.220 (the owner: «сделай явно чтобы было понятно»): a set as a row - a number, its things' icons and
// names, «Надягти» (or «✓ Надіто»), «Зберегти надіте», «Очистити»
struct SetIconV {
    Rml::String src;
    float w = 0, h = 0;
};
struct SetRowV {
    Rml::String number, things;
    std::vector<SetIconV> icons;
    bool saved = false, on = false, focus = false;
    int hot = -1;  // the pointer over «Надягти» (0), «Зберегти надіте» (1), «Очистити» (2)
};
struct Model {
    float base = 12;  // the window's scale in pixels as 12 of its own (its sizes in rem)
    Rml::String ground = "#00000000", title, hotkey, cards, drag, pickTitle, pickNone, pickCount;
    Rml::String hero;  // the character in the middle
    float heroW = 0, heroH = 0;
    bool turns = false;  // ◀ ▶ shown: it turns
    int turnHot = -1;    // the pointer over ◀ (0) or ▶ (1)
    // 3.0.18-beta.114, .116: the cart off, the falcon let go, off the Peco - its words ("" none of them), its sign;
    // .117 (the owner: «подтверждение да нет»): pressed, it asks - over Yes (0) or No (1)
    Rml::String mountOff, mountIcon, askYes, askNo;
    float mountIconSide = 0;
    bool mountHot = false, mountAsk = false;
    int askHot = -1;
    bool closeHot = false, picking = false, pad = false;
    std::vector<SlotV> left, right;
    SlotV ammo;
    std::vector<PickV> picks;
    std::vector<PadV> padItems;
    std::vector<SetRowV> setRows;
    Rml::String setsTitle, setsNote, putWord, wornWord, keepWord, clearWord;
};
struct Sources {  // the pictures as RmlUi's sources
    std::function<std::string(const panel::Picture*)> icon;
    std::function<std::string(int button, float h, float& w)> badge;  // the controller's button `h` high, its width
    std::function<std::string(int side)> mount;                      // the sign's picture
};

const char* rml();
void bind(Rml::DataModelConstructor& c, Model& m);
void fill(Model& m, const equipwin::Data& d, const equipwin::Show& sh, const equipwin::Texts& t, float scale,
          const Sources& from);
bool refit(Rml::ElementDocument* doc, equipwin::Layout& L);

}  // namespace uagfx::uikit::equip
