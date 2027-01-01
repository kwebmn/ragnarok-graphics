#include "uikit/companion_live.hpp"

#include <RmlUi/Core.h>

#include <algorithm>

#include "core/settings/strings.hpp"
#include "uikit/hits.hpp"

namespace uagfx::uikit::companion {
namespace {

namespace cp = uagfx::companion;
using cp::Part;
using padglyph::Button;

const char* kRml = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw cmp" data-style-font-size="base + 'px'" data-style-background-color="ground">
<div class="head" data-hit="title"><span class="title">{{title}}</span></div>
<div class="x" data-hit="close" data-class-hot="over == 'close'"><span class="cxa"></span><span
  class="cxb"></span></div>
<div class="nrow"><span class="cn">{{name}}</span><span class="clv">{{level}}</span></div>
<div class="bars"><div class="b" data-for="b : bars"><div class="bl"><span class="k">{{b.label}}</span><span
  class="v">{{b.value}}</span></div><div class="track"><div data-attr-class="'fill ' + b.cls"
  data-style-width="b.fill + '%'"></div></div></div></div>
<div class="facts"><div class="f" data-for="f : facts"><span class="k">{{f.label}}</span><span
  data-attr-class="f.cls">{{f.value}}</span></div></div>
<div class="cstats"><div class="cst" data-for="st : stats"><span class="k">{{st.name}}</span><span
  class="v">{{st.value}}</span></div></div>
<div class="feed" data-if="feed != ''" data-hit="feed" data-class-hot="feedLit || over == 'feed'"
  data-class-focus="feedLit">{{feed}}</div>
<div class="shd">{{skillsHead}}</div>
<div class="sks"><div class="dash" data-if="skills.size == 0">&#x2014;</div><div class="sk"
  data-for="r, i : skills" data-hit="skill" data-attr-data-index="i" data-class-hot="r.hot"
  data-class-pad="r.lit"><span class="skn">{{r.name}}</span><span class="ar" data-hit="less"
  data-attr-data-index="i" data-class-off="!r.steps" data-class-hot="r.over == 'less'">&#x2039;</span><span
  class="slv" data-class-gold="r.below">{{r.level}}</span><span class="ar" data-hit="more"
  data-attr-data-index="i" data-class-off="!r.steps" data-class-hot="r.over == 'more'">&#x203A;</span><span
  class="plus" data-if="raise" data-hit="plus" data-attr-data-index="i" data-class-off="!r.rises"
  data-class-hot="r.over == 'plus'">+</span></div></div>
<div class="rm" data-if="!pad" data-hit="remove" data-class-hot="over == 'remove'">{{remove}}</div>
<div class="pads" data-if="pad"><div class="pb" data-for="b : buttons"><img data-attr-src="b.glyph"
  data-style-width="b.w + 'px'" data-style-height="b.h + 'px'"/><span>{{b.words}}</span></div></div>
</body></rml>)RML";

// Its parts as the markup calls them, the upper ones first
constexpr Named<Part> kParts[] = {{Part::Close, "close"}, {Part::Feed, "feed"}, {Part::Remove, "remove"},
                                  {Part::Plus, "plus"},   {Part::Less, "less"}, {Part::More, "more"},
                                  {Part::Skill, "skill"}, {Part::Title, "title"}};

GaugeV gauge(const std::string& label, long long now, long long most, const char* cls) {
    GaugeV v;
    v.label = label, v.cls = cls;
    v.value = std::to_string(now) + " / " + std::to_string(most);
    if (most > 0 && now > 0) v.fill = 100 * std::min(1.0f, float(now) / float(most));
    return v;
}

}  // namespace

const char* rml() { return kRml; }

void bind(Rml::DataModelConstructor& c, Model& m) {
    bits(c);
    rows<GaugeV>(c, "label", &GaugeV::label, "value", &GaugeV::value, "cls", &GaugeV::cls, "fill", &GaugeV::fill);
    rows<FactV>(c, "label", &FactV::label, "value", &FactV::value, "cls", &FactV::cls);
    rows<StatV>(c, "name", &StatV::name, "value", &StatV::value);
    rows<SkillV>(c, "name", &SkillV::name, "level", &SkillV::level, "over", &SkillV::over, "hot", &SkillV::hot, "lit",
                 &SkillV::lit, "steps", &SkillV::steps, "rises", &SkillV::rises, "below", &SkillV::below);
    c.Bind("ground", &m.ground);
    c.Bind("base", &m.base);
    c.Bind("title", &m.title);
    c.Bind("name", &m.name);
    c.Bind("level", &m.level);
    c.Bind("feed", &m.feed);
    c.Bind("skillsHead", &m.skillsHead);
    c.Bind("remove", &m.remove);
    c.Bind("over", &m.over);
    c.Bind("feedLit", &m.feedLit);
    c.Bind("raise", &m.raise);
    c.Bind("pad", &m.pad);
    c.Bind("bars", &m.bars);
    c.Bind("facts", &m.facts);
    c.Bind("stats", &m.stats);
    c.Bind("skills", &m.skills);
    c.Bind("buttons", &m.buttons);
}

void fill(Model& m, const cp::Info& i, const cp::Show& sh, const cp::Texts& t, float scale, const Sources& from) {
    const bool homun = i.who == cp::Who::Homun;
    const auto n = [](int v) { return std::to_string(v); };
    m.base = 12 * scale;
    m.title = t.title, m.name = i.name, m.level = settings::fmt(t.level, {n(i.level)});
    m.over = wordOf(kParts, sh.over.part);
    m.bars = {gauge("HP", i.hp, i.maxHp, "bhp"), gauge("SP", i.sp, i.maxSp, "bsp")};
    if (homun) {
        m.bars.push_back(gauge("EXP", i.exp, i.maxExp, "bexp"));
        m.bars.push_back(gauge(t.hunger, i.hunger, 100, "bfull"));
        m.facts = {{t.closeness, t.close, "fv love"}};
    } else {
        m.facts = {{t.facts[0], i.ends, "fv gold"}, {t.facts[1], n(i.loyalty), "fv"},
                   {t.facts[2], n(i.summons), "fv"}, {t.facts[3], n(i.kills), "fv"}};
    }
    m.stats = {{"ATK", n(i.stats[0])}, {"MATK", n(i.stats[1])}, {"HIT", n(i.stats[2])}, {"CRIT", n(i.stats[3])},
               {"DEF", n(i.stats[4])}, {"MDEF", n(i.stats[5])}, {"FLEE", n(i.stats[6])},
               {"ASPD", n(cp::aspd(i.delay))}};

    m.pad = sh.pad;
    m.feed = homun ? t.feed : "";
    m.feedLit = homun && sh.pad && sh.row < 0;
    m.skillsHead = settings::fmt(t.skillsHead, {n(i.points)});
    m.raise = homun;
    m.skills.clear();
    for (int row = 0; row < int(i.skills.size()); ++row) {
        const cp::Skill& k = i.skills[size_t(row)];
        SkillV v;
        v.name = k.name;
        v.level = settings::fmt(t.skillLevel, {cp::levelWords(k)});
        v.below = k.usable && cp::useOf(k.use, k.level) < k.level;
        v.steps = cp::stepsUse(i, row), v.rises = homun && cp::rises(i, row);
        v.hot = sh.over == cp::Hit{Part::Skill, row};
        if (sh.over.index == row && !v.hot) v.over = m.over;
        v.lit = sh.pad && sh.row == row;
        m.skills.push_back(std::move(v));
    }
    m.remove = t.remove;

    m.buttons.clear();
    if (!sh.pad) return;
    const auto press = [&](Button which, const std::string& words) {
        m.buttons.push_back(button(from, which, words, scale));
    };
    if (cp::usable(i, sh.row)) press(Button::A, t.use);
    else if (homun && sh.row < 0) press(Button::A, t.feed);
    if (homun && cp::rises(i, sh.row)) press(Button::X, t.raise);
    press(Button::B, t.shut);
}

bool refit(Rml::ElementDocument* doc, cp::Layout& L) { return spotted(doc, kParts, L); }

}  // namespace uagfx::uikit::companion
