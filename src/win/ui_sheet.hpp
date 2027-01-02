#pragma once
#include <cstdio>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "core/game_field.hpp"
#include "core/pad_glyphs.hpp"
#include "core/uaui_mesh.hpp"
#include "core/ui_sheet_model.hpp"
#include "core/ui_theme.hpp"
#include "core/ui_icons.hpp"
#include "core/window_panel.hpp"
#include "uikit/fills.hpp"
#include "uikit/in_sight.hpp"
#include "win/picture_draw.hpp"
#include "win/uaui.hpp"

namespace uagfx::win::uisheet {

// 3.0.18-beta.28 (the plan 2026-11-09-uaui-migration, stage 5 - by hand): a window or a card in
// RmlUi's markup as its own code lays it out - its glass, the boxes under the icons (cells, fields, buttons by the
// theme's classes: .sh .cell, .sh .btn.main ...), the icons, the boxes over them (plates, pills, the tip), the words
// where the window's core places them. Each window fills it by hand from its layout and state; drawn only (passive):
// the window's clicks, drags, wheel and keys stay its own. One per window, on the game's thread.
struct Box {
    float x = 0, y = 0, w = 0, h = 0, r = 0, e = 0, op = 1;
    Rml::String cls;
    // 3.0.18-beta.29: a box by its own colours (rect()) instead of a class - never empty (the hidden one's evaluated)
    bool paint = false;
    Rml::String bg = "#00000000", bd = "#00000000";
};
struct Icon {
    float x = 0, y = 0, w = 0, h = 0, op = 1;
    Rml::String src;
};
struct Word {
    float x = 0, y = 0, w = 0, h = 0, px = 12, lh = 0;  // lh: the line's height (the box's for one line)
    Rml::String text, colour, cls;
};
// 3.0.18-beta.32: an arc (<ua-ring>) - its box, `value` of the circle from `start` degrees clockwise (0 at 3 o'clock),
// `width` dp at its edge (a pie to the middle with `sector`), the colours #rrggbbaa
struct Ring {
    float x = 0, y = 0, size = 0, value = 1, start = 0, width = 4;
    bool sector = false;
    Rml::String fill = "#00000000", track = "#00000000";
};

// 3.0.18-beta.70 (the big six, C): what a sheet says compared - only what changed is evaluated again
inline bool operator==(const Box& a, const Box& b) {
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h && a.r == b.r && a.e == b.e && a.op == b.op &&
           a.cls == b.cls && a.paint == b.paint && a.bg == b.bg && a.bd == b.bd;
}
inline bool operator==(const Icon& a, const Icon& b) {
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h && a.op == b.op && a.src == b.src;
}
inline bool operator==(const Word& a, const Word& b) {
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h && a.px == b.px && a.lh == b.lh && a.text == b.text &&
           a.colour == b.colour && a.cls == b.cls;
}
inline bool operator==(const Ring& a, const Ring& b) {
    return a.x == b.x && a.y == b.y && a.size == b.size && a.value == b.value && a.start == b.start &&
           a.width == b.width && a.sector == b.sector && a.fill == b.fill && a.track == b.track;
}

struct Content {
    // 3.0.24-beta.19: its colours in this group's theme (the sheet's document's: Sheet::frame sets it)
    uitheme::Group group = uitheme::Group::Windows;
    float w = 0, h = 0, op = 1;  // op: the whole one's opacity (3.0.18-beta.32: the quiet chat)
    Box glass;  // w 0: none
    Rml::String ground = "#00000000";  // 3.0.18-beta.86: never an empty style value, even before the first fill
    // 3.0.27-beta.57: the plain boxes that move every frame (fill()) - one element for them all, under everything
    std::vector<uikit::Fill> fills;
    uagfx::uaui::Triangles mesh;  // 3.0.29-beta.76: triangles of its own over them, colours alone (uikit/triangles)
    std::vector<Box> under, over;
    Box map;  // 3.0.29-beta.45: a map's square (<ua-map id="map">, uikit/map_square) under `icons`; w 0 none
    std::vector<Icon> icons;
    std::vector<Word> words;
    std::vector<Ring> rings;  // drawn after `under`, before the clipped view and `icons`
    std::vector<Icon> top;    // 3.0.18-beta.33: pictures over everything (the login's ▾ list)
    std::vector<Box> topBoxes;    // 3.0.18-beta.45: boxes and words over everything (▾'s list over the card's words)
    std::vector<Word> topWords;
    // 3.0.18-beta.29: a scrolled view (the skills' tree) - its boxes and icons in the window's pixels, cut at `clip`;
    // drawn after `under`, before `icons`
    Box clip;
    std::vector<Box> clipped;
    std::vector<Icon> clippedIcons;
    std::vector<Word> clippedWords;  // 3.0.18-beta.41
    // 3.0.27-beta.84 (F202): the field one types into, w 0 none - its words at their own size (the others shrink to
    // their box), the caret seen however long they are; where it stands and what is chosen: core/game_field's
    Word typed{0, 0, 0, 0, 12, 0, "", "#00000000", "word"};
    int caret = -1, anchor = -1;

    // a box by the theme's class (none when it has no size)
    void add(std::vector<Box>& to, const panel::Box& b, float r, const char* cls, float edge = 0, float op = 1) {
        if (b.w > 0 && b.h > 0) to.push_back(Box{b.x, b.y, b.w, b.h, r, edge, op, cls});
    }
    // a box by its colours, as panel::roundRect(fill, fillA, edge, edgeA, width); `opacity` the next ones' (all)
    float opacity = 1;
    void rect(std::vector<Box>& to, const panel::Box& b, float r, uint32_t fill, float fillA, uint32_t edge = 0,
              float edgeA = 0, float width = 0) {
        if (b.w <= 0 || b.h <= 0) return;
        // 3.0.18-beta.54: in the theme - its colours, corners and edges
        Box x{b.x, b.y, b.w, b.h, r * uaui::themeRadius(), edgeA > 0 ? width * uaui::themeEdge() : 0, opacity, "paint"};
        x.paint = true;
        x.bg = rgba(fill, fillA);
        x.bd = rgba(edge, edgeA);
        to.push_back(x);
    }
    // a plain box, no corners and no edge, of those that are said anew each frame (the bars over the monsters)
    void fill(const panel::Box& b, uint32_t rgb, float a) {
        if (b.w > 0 && b.h > 0) fills.push_back(uikit::Fill{b.x, b.y, b.w, b.h, colour(rgb, a)});
    }
    uint32_t colour(uint32_t rgb, float a) const {  // in the theme, 0xrrggbbaa
        a = uitheme::groundAlpha(uitheme::active(group), rgb, a);  // 3.0.24-beta.33: a light ground less see-through
        const int alpha = a <= 0 ? 0 : a >= 1 ? 255 : int(a * 255 + 0.5f);
        return (uaui::themed(rgb, group) & 0xFFFFFF) << 8 | uint32_t(alpha);
    }
    Rml::String rgba(uint32_t rgb, float a) const {
        char b[16];
        std::snprintf(b, sizeof b, "#%08x", unsigned(colour(rgb, a)));
        return b;
    }
    Rml::String hex(uint32_t rgb) const {  // 3.0.24-beta.19: a word's colour, in the theme
        char b[16];
        std::snprintf(b, sizeof b, "#%06x", unsigned(uaui::themed(rgb, group) & 0xFFFFFF));
        return b;
    }
    // the words of a window's core (any of its Words: box, text, rgb, px, bold, align)
    template <typename W>
    void say(const std::vector<W>& in, float dx = 0, float dy = 0) {  // dx, dy: the words' boxes moved
        sayInto(words, in, dx, dy);
    }
    template <typename W>
    void sayInto(std::vector<Word>& to, const std::vector<W>& in, float dx = 0, float dy = 0) {
        char colour[16];
        for (W x : in) {
            x.box.x += dx, x.box.y += dy;
            std::snprintf(colour, sizeof colour, "#%06x", unsigned(uaui::themed(x.rgb, group) & 0xFFFFFF));
            const char* align = x.align == decltype(x.align)::Right    ? " right"
                                : x.align == decltype(x.align)::Center ? " centre"
                                                                       : "";
            Word w{x.box.x, x.box.y, x.box.w, x.box.h, x.px, x.box.h, x.text, colour,
                   std::string(x.bold ? "word bold" : "word") + align};
            if (typedIn(x, 0)) typed = std::move(w);
            else to.push_back(std::move(w));
        }
    }

private:
    template <typename W>
    static auto typedIn(const W& w, int) -> decltype(bool(w.typed)) {
        return w.typed;
    }
    template <typename W>
    static bool typedIn(const W&, long) {  // a core's Words with no fields among them
        return false;
    }
};

// 3.0.18-beta.31: the words a part builds for GDI (win/picture_draw's: wide, DT_ alignment, broken lines, the halo)
void sayGdi(Content& c, const std::vector<Words>& in);

// 3.0.18-beta.60, .73: a live window's controls the pad walks (uikit/in_sight): `at` each frame it is shown - its
// document, their selector, its place; `gone` when it is not; `ring` draws the gold ring on one (null: none)
class NavSet {
public:
    void at(int kind, Rml::ElementDocument* root, const char* selector, int x, int y);
    void gone();
    std::function<void(const panel::Box*)> ring;
    uikit::Walk walk_;
    Rml::ElementDocument* root_ = nullptr;
    const char* selector_ = "";
    int x_ = 0, y_ = 0;
};

class Sheet;
// 3.0.18-beta.36: a core part's markup data (core/ui_sheet_model) into the sheet - its layers, its pictures and icons
// (made once by the sheet), its words
void fromModel(Content& c, const sheet::Model& m, Sheet& sheet);

class Sheet {
public:
    // Shown at (x, y) when uaUI is ready and `on`; `gen` another one: `fill` called and everything said again.
    // `window`: drawn with the windows (over the panels). False: the caller draws its own picture
    bool frame(const char* name, bool on, bool window, int x, int y, int gen,
               const std::function<void(Content&)>& fill);
    // A picture of the driver's as an icon's source (its texture again when its pixels change)
    std::string icon(const panel::Picture* p);
    // One made once by its key (`paint` into a w x h picture), as an icon's source
    std::string made(const std::string& key, int w, int h, const std::function<void(panel::Picture&)>& paint);
    // 3.0.18-beta.31: the controller's button `button` (padglyph::Button) `h` high at (x, y) as an icon
    void glyph(Content& c, int button, bool sony, float x, float y, float h);
    // The glass's ground: the window's colour at the windows' opacity
    // 3.0.24-beta.19: in the theme of `g` - the group of the window it is the ground of
    static std::string ground(uint32_t rgb, float opacity, uitheme::Group g);
    // 3.0.18-beta.43: called from a window's draw (the stack's order): its document at its place in the stack
    void raise() {
        if (top) return;  // 3.0.18-beta.69: the top layer's stay over everything
        doc_.raise(10 + uaui::windowRank());
        doc_.mark(uaui::windowMarked());  // 3.0.18-beta.44: the stack's gold edge
    }
    bool anywhere = false;  // 3.0.18-beta.33: set before the first frame - shown outside the world too (the login's)
    bool world = false;     // 3.0.18-beta.38: set before the first frame - with the world's overlays, under the parts
    bool top = false;       // 3.0.18-beta.69: set before the first frame - over everything (Layer::Top)

    // the runtime's
    int x_ = 0, y_ = 0;
    uaui::Doc& doc() { return doc_; }

private:
    uaui::Doc doc_;
    Content c_;
    Rml::String fills_;  // 3.0.27-beta.57: c_.fills as their element reads them (uikit/fills)
    bool meshed_ = false;  // triangles are up (Content::mesh)
    gamefield::Caret caret_;  // 3.0.27-beta.84: c_.typed's
    int gen_ = -1;
    std::map<std::string, panel::Picture> made_;
    std::map<std::string, std::string> sources_;
};

// 3.0.18-beta.60: the pad on a window that has no commands of its own - the D-pad walks its controls (a gold ring on
// the one chosen, brought into the sight of its list), A clicks it as the mouse would; false: no such window
enum class NavCommand { Up, Down, Left, Right, Press };
bool padNav(int kind, NavCommand c);
bool hasNav(int kind);
// 3.0.24-beta.57 (the full check's tour): the window's pad ring - its box's place, -1 none chosen yet, -2 no ring
int navFocus(int kind);

}  // namespace uagfx::win::uisheet
