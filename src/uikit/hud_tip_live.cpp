#include "uikit/hud_tip_live.hpp"

#include <RmlUi/Core.h>

#include "uikit/model.hpp"

namespace uagfx::uikit::paneltip {

const char* rml() {
    return R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="ht" data-style-width="w + 'px'" data-style-height="h + 'px'" data-style-font-size="s + 'px'">
<div class="glass"></div>
<span class="line" data-for="l : lines" data-class-bold="l.bold" data-style-left="l.x + 'px'"
  data-style-top="l.y + 'px'" data-style-width="l.w + 'px'" data-style-height="l.h + 'px'"
  data-style-line-height="l.h + 'px'" data-style-font-size="l.px + 'px'"
  data-style-color="l.colour">{{l.text}}</span>
</body></rml>)RML";
}

void bind(Rml::DataModelConstructor& c, Model& m) {
    rows<LineV>(c, "text", &LineV::text, "colour", &LineV::colour, "x", &LineV::x, "y", &LineV::y, "w", &LineV::w, "h",
                &LineV::h, "px", &LineV::px, "bold", &LineV::bold);
    c.Bind("w", &m.w);
    c.Bind("h", &m.h);
    c.Bind("s", &m.s);
    c.Bind("lines", &m.lines);
}

Model modelOf(const hudtip::Tip& t, std::string (*colour)(uint32_t rgb)) {
    Model m;
    m.w = t.box.w, m.h = t.box.h, m.s = t.scale;
    for (const hudtip::Line& l : t.lines)
        m.lines.push_back(LineV{l.text, colour(l.rgb), l.box.x, l.box.y, l.box.w, l.box.h, l.px, l.bold});
    return m;
}

}  // namespace uagfx::uikit::paneltip
