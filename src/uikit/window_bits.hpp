#pragma once
#include <cmath>
#include <functional>
#include <string>

#include "core/pad_glyphs.hpp"
#include "core/scroll_bar.hpp"
#include "core/window_panel.hpp"
#include "uikit/model.hpp"

namespace uagfx::uikit {

// 3.0.29-beta.57 (the audit 31.12, task 16): what more than one of the windows' documents has in it

struct Sources {  // its pictures as RmlUi's sources (win/live_part sources())
    std::function<std::string(const panel::Picture*)> icon;
    std::function<std::string(int button, float high, float& wide)> badge;  // the controller's button, its width
};

struct ButtonV {  // one of the controller's buttons, 17 px of the window's own high, and what it does
    Rml::String glyph, words;
    float w = 0, h = 0;
};
inline ButtonV button(const Sources& from, padglyph::Button which, const std::string& words, float scale) {
    ButtonV v;
    v.h = std::round(17 * scale);
    v.glyph = from.badge(int(which), v.h, v.w);
    v.words = words;
    return v;
}

struct BarV {  // a scroll bar's thumb, per cent of its track; size 0: nothing to scroll
    float at = 0, size = 0;
};
inline BarV bar(const scrollbar::Thumb& t) { return {100 * t.at, 100 * t.size}; }

inline void bits(Rml::DataModelConstructor& c) {
    rows<ButtonV>(c, "glyph", &ButtonV::glyph, "words", &ButtonV::words, "w", &ButtonV::w, "h", &ButtonV::h);
    if (auto b = c.RegisterStruct<BarV>()) members(b, "at", &BarV::at, "size", &BarV::size);
}

}  // namespace uagfx::uikit
