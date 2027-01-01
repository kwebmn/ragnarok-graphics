#include "uikit/menu_live.hpp"

#include <algorithm>

#include "core/settings/strings.hpp"
#include "uikit/model.hpp"

namespace uagfx::uikit::menu {

namespace mw = uagfx::menuwin;
using settings::Text;

const char* rml() {
    return R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw mnu" data-style-background-color="ground" data-class-dead="dead" data-class-wide="hits.size > 0"
  data-class-keys="keys">
<div class="mnt">{{title}}</div>
<div class="mnh" data-if="hits.size > 0"><div class="mnht">{{hits_title}}</div>
  <div class="mnhr" data-for="h, i : hits" data-class-last="i == 0">{{h}}</div></div>
<div class="mnk" id="keys" data-if="keys" data-style-max-height="room"><div class="mnkr" data-for="k : lines">
  <div class="mnkk" data-if="k.keys != ''">{{k.keys}}</div><div class="mnkw">{{k.what}}</div></div></div>
<div class="mnb ctl" data-for="b, i : buttons" data-class-first="b.first" data-class-apart="b.apart"
  data-class-on="i == focus" data-event-click="menu_press(i)"><span class="mnbw">{{b.words}}</span
  ><span class="mnbk" data-if="b.key != ''">{{b.key}}</span></div>
</body></rml>)RML";
}

void bind(Rml::DataModelConstructor& c, Model& m) {
    rows<ButtonV>(c, "words", &ButtonV::words, "key", &ButtonV::key, "first", &ButtonV::first, "apart",
                  &ButtonV::apart);
    rows<KeyV>(c, "keys", &KeyV::keys, "what", &KeyV::what);
    c.RegisterArray<std::vector<Rml::String>>();
    c.Bind("title", &m.title);
    c.Bind("hits_title", &m.hitsTitle);
    c.Bind("room", &m.room);
    c.Bind("dead", &m.dead);
    c.Bind("keys", &m.keys);
    c.Bind("focus", &m.focus);
    c.Bind("hits", &m.hits);
    c.Bind("lines", &m.lines);
    c.Bind("buttons", &m.buttons);
}

Model modelOf(const Shown& s, const std::function<std::string(Text)>& say, float scale, int screen) {
    Model m;
    m.focus = s.focus;
    if (s.keys) {
        m.keys = true;
        m.title = say(Text::MenuKeys);
        m.room = std::to_string(std::max(60, screen - int(kAroundKeys * scale))) + "px";
        for (const mw::KeyLine& k : s.lines) m.lines.push_back({k.keys, k.what});
        m.buttons.push_back({say(Text::MenuKeysBack), s.esc});
        return m;
    }
    m.dead = s.kind != mw::Kind::Alive;
    m.title = say(m.dead ? Text::MenuDead : Text::MenuTitle);
    if (m.dead) m.hitsTitle = s.hitsTitle, m.hits = s.hits;
    for (const mw::Action a : mw::actions(s.kind)) {
        ButtonV b;
        b.words = say(mw::textOf(a));
        b.first = m.dead && m.buttons.empty();
        b.apart = mw::groupStart(s.kind, a);
        b.key = a == mw::Action::Back ? s.esc : int(m.buttons.size()) == s.focus ? s.enter : "";
        m.buttons.push_back(std::move(b));
    }
    return m;
}

}  // namespace uagfx::uikit::menu
