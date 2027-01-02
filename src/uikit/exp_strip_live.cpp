#include "uikit/exp_strip_live.hpp"

#include <RmlUi/Core.h>

#include <cmath>

#include "uikit/model.hpp"

namespace uagfx::uikit::expbar {
namespace {

// A bar of it, `B` the model's
#define UAGFX_WORD(B, CLASS, NAME) \
    "<span class=\"w " CLASS "\" data-if=\"" B "." NAME ".text != ''\" data-style-left=\"" B "." NAME \
    ".x + 'px'\">{{" B "." NAME ".text}}</span>\n"
#define UAGFX_BAR(B) \
    "<div class=\"bar\" data-if=\"" B ".on\" data-style-left=\"" B ".x + 'px'\" data-style-top=\"" B \
    ".y + 'px'\" data-style-width=\"" B ".w + 'px'\" data-style-height=\"" B ".h + 'px'\">\n" \
    "<div class=\"fill " B "\" data-class-last=\"" B ".last\" data-style-width=\"" B ".f + '%'\"></div>\n" \
    "<div class=\"tick\" data-for=\"t : ticks\" data-style-left=\"t + '%'\"></div>\n" \
    "<div class=\"flash\" data-if=\"" B ".lit > 0\" data-style-left=\"" B ".f + '%'\" data-style-opacity=\"" B \
    ".lit\"></div>\n" \
    UAGFX_WORD(B, "lv", "level") UAGFX_WORD(B, "pc", "pct") \
    "<span class=\"w gn\" data-if=\"" B ".gain.text != ''\" data-style-left=\"" B ".gain.x + 'px'\" " \
    "data-style-opacity=\"" B ".gop\">{{" B ".gain.text}}</span>\n" \
    UAGFX_WORD(B, "nu", "numbers") UAGFX_WORD(B, "lf", "left") "</div>\n"

const char* kRml =
    "<rml><head><link type=\"text/rcss\" href=\"uaui:theme.rcss\"/></head>\n"
    "<body class=\"xb\" data-style-width=\"w + 'px'\" data-style-height=\"h + 'px'\">\n"
    "<div class=\"band\" data-class-words=\"words\" data-style-top=\"h - sh + 'px'\" data-style-height=\"sh + 'px'\">\n"
    UAGFX_BAR("base") UAGFX_BAR("job")
    "</div>\n"
    "<span class=\"gain\" data-if=\"gain_on\" data-style-bottom=\"sh + 'px'\" data-style-opacity=\"gain_op\">{{gain}}"
    "</span>\n</body></rml>";

#undef UAGFX_BAR
#undef UAGFX_WORD

BarV barOf(const expstrip::Bar& b, const charblock::ExpWords& e, const Shown& s, const expstrip::Measure& width) {
    BarV v;
    v.on = true;
    v.last = b.last;
    v.x = b.x, v.y = b.y, v.w = b.w, v.h = b.h;
    v.f = b.fill * 100;
    v.lit = s.lit[b.job ? 1 : 0];
    if (!s.strip.words) return v;
    const expstrip::Words w = expstrip::wordsIn(b.w, e, s.strip.scale, width);
    const auto word = [](const expstrip::Word& from) { return WordV{from.text, std::round(from.x)}; };
    v.level = word(w.level), v.pct = word(w.pct), v.gain = word(w.gain), v.numbers = word(w.numbers);
    v.left = word(w.left);
    v.gop = s.gain;
    return v;
}

}  // namespace

const char* rml() { return kRml; }

void bind(Rml::DataModelConstructor& c, Model& m) {
    if (auto h = c.RegisterStruct<WordV>()) members(h, "text", &WordV::text, "x", &WordV::x);
    if (auto h = c.RegisterStruct<BarV>())
        members(h, "on", &BarV::on, "last", &BarV::last, "x", &BarV::x, "y", &BarV::y, "w", &BarV::w, "h", &BarV::h,
                "f", &BarV::f, "lit", &BarV::lit, "gop", &BarV::gop, "level", &BarV::level, "pct", &BarV::pct, "gain",
                &BarV::gain, "numbers", &BarV::numbers, "left", &BarV::left);
    c.RegisterArray<std::vector<float>>();
    c.Bind("w", &m.w);
    c.Bind("h", &m.h);
    c.Bind("sh", &m.sh);
    c.Bind("words", &m.words);
    c.Bind("base", &m.base);
    c.Bind("job", &m.job);
    c.Bind("gain", &m.gain);
    c.Bind("gain_on", &m.gainOn);
    c.Bind("gain_op", &m.gainOp);
    c.Bind("ticks", &m.ticks);
}

Model modelOf(const Shown& s, int targetWidth, const expstrip::Measure& width) {
    Model m;
    m.w = float(targetWidth);
    m.sh = float(s.strip.height);
    m.words = s.strip.words;
    m.h = m.sh + (m.words ? 0.0f : std::ceil(24 * s.strip.scale));  // the label's room over the thin lines
    for (const expstrip::Bar& b : s.strip.bars) (b.job ? m.job : m.base) = barOf(b, s.words[b.job ? 1 : 0], s, width);
    m.gain = m.words ? std::string() : s.label;
    m.gainOn = !m.gain.empty() && s.gain > 0;
    m.gainOp = s.gain;
    return m;
}

}  // namespace uagfx::uikit::expbar
