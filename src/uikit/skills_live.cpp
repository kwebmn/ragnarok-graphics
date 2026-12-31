#include "uikit/skills_live.hpp"

#include <RmlUi/Core.h>

#include <algorithm>
#include <cmath>
#include <set>

#include "core/settings/strings.hpp"
#include "core/skill_plan.hpp"
#include "uikit/hits.hpp"
#include "uikit/model.hpp"

namespace uagfx::uikit::skills {
namespace {

namespace kw = uagfx::skillwin;
namespace tv = uagfx::skilltreeview;
using kw::Part;

const char* kRml = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw skl" data-style-font-size="base + 'px'" data-class-treeon="tree" data-style-background-color="ground">
<div class="head" data-hit="title"><span class="title">{{title}}</span><span class="hk">{{hotkey}}</span>
<span class="gap"></span><div class="hbt plan" data-hit="planbtn" data-class-on="plan"
  data-class-hot="over == 'planbtn'">{{planWord}}</div><div class="hbt v l" data-hit="viewlist" data-class-on="!tree"
  data-class-hot="over == 'viewlist'">{{listWord}}</div><div class="hbt v r" data-hit="viewtree" data-class-on="tree"
  data-class-hot="over == 'viewtree'">{{treeWord}}</div></div>
<div class="x" data-hit="close" data-class-hot="over == 'close'"><span class="cxa"></span><span
  class="cxb"></span></div>
<div class="tabs"><div class="tab" data-for="t, i : tabs" data-hit="tab" data-attr-data-index="i" data-class-on="t.on"
  data-class-hot="t.hot">{{t.name}}</div></div>
<div class="notice" data-if="notice != ''">{{notice}}</div>
<div class="choices" data-if="choices.size > 0"><div class="choice" data-for="c, i : choices" data-hit="choice"
  data-attr-data-index="i" data-class-on="c.on" data-class-hot="c.hot">{{c.name}}</div></div>
<div class="body">
<div class="rows" data-if="!tree" data-class-scrolls="up.size > 0"><div class="row" data-for="r : rows" data-hit="row"
  data-attr-data-index="r.index" data-class-unused="r.index < 0" data-class-hot="r.hot" data-class-focus="r.focus"
  data-class-learned="r.learned" data-class-closed="r.closed" data-class-planned="r.planned" data-class-shut="r.shut"
  data-class-last="r.last"><div class="ic" data-hit="icon" data-attr-data-index="r.index"><img data-if="r.icon != ''"
  data-attr-src="r.icon" data-style-width="side + 'px'" data-style-height="side + 'px'"/></div><div class="tx"><div
  class="nm">{{r.name}}</div><div class="inf">{{r.info}}</div></div><div class="use" data-if="r.use != ''"><span
  class="ar" data-hit="less" data-attr-data-index="r.index" data-class-on="r.less"
  data-class-hot="r.over == 'less'">&#x2039;</span><span class="un">{{r.use}}</span><span class="ar" data-hit="more"
  data-attr-data-index="r.index" data-class-on="r.more" data-class-hot="r.over == 'more'">&#x203A;</span></div><span
  class="minus" data-if="r.minus" data-hit="minus" data-attr-data-index="r.index"
  data-class-hot="r.over == 'minus'">&#x2212;</span><span class="lvl">{{r.level}}</span><div class="pl"><span
  class="plus" data-if="r.plus" data-hit="plus" data-attr-data-index="r.index" data-class-plan="plan"
  data-class-hot="r.over == 'plus'">+</span></div></div><div class="bar up" data-if="up.size > 0"
  data-hit="barv"><div class="th" data-style-top="up.at + '%'" data-style-height="up.size + '%'"></div></div></div>
<div class="tree" data-if="tree"><div class="view" data-hit="view"><div class="sheet" data-class-lit="about"
  data-style-left="sheetX + 'px'" data-style-top="sheetY + 'px'"><div class="ln" data-for="l : links"
  data-class-on="l.on" data-class-met="l.met" data-style-left="l.x + 'px'" data-style-top="l.y + 'px'"
  data-style-width="l.w + 'px'" data-style-height="l.h + 'px'"></div><div class="nd" data-for="n : nodes"
  data-hit="row" data-attr-data-index="n.index" data-style-left="n.x + 'px'" data-style-top="n.y + 'px'"
  data-class-learned="n.learned" data-class-closed="n.closed" data-class-hot="n.hot" data-class-planned="n.planned"
  data-class-chain="n.chain" data-class-focus="n.focus"><div class="fr"></div><div class="ic" data-hit="icon"
  data-attr-data-index="n.index"><img data-if="n.icon != ''" data-attr-src="n.icon" data-style-width="side + 'px'"
  data-style-height="side + 'px'"/></div><div class="nm">{{n.name}}</div><div class="lvl">{{n.level}}</div><span
  class="plus" data-if="n.plus" data-hit="plus" data-attr-data-index="n.index" data-class-plan="plan"
  data-class-hot="n.over == 'plus'">+</span><span class="minus" data-if="n.minus" data-hit="minus"
  data-attr-data-index="n.index" data-class-hot="n.over == 'minus'">&#x2212;</span></div></div></div><div
  class="bar up" data-if="up.size > 0" data-hit="barv"><div class="th" data-style-top="up.at + '%'"
  data-style-height="up.size + '%'"></div></div><div class="bar level" data-if="level.size > 0" data-hit="barh"><div
  class="th" data-style-left="level.at + '%'" data-style-width="level.size + '%'"></div></div></div>
<div class="side" data-if="tree"><div class="hint" data-if="!about">{{sideHint}}</div><div class="fname"
  data-if="about">{{facts.name}}</div><div class="flvl" data-if="about" data-class-learned="facts.learned"
  data-class-planned="facts.planned">{{facts.level}}</div><div class="finfo"
  data-if="about && facts.info != ''">{{facts.info}}</div><div class="fpart"
  data-if="about && facts.needs.size > 0"><div class="fhead">{{needsHead}}</div><div class="need"
  data-for="n : facts.needs" data-class-met="n.met"><span class="nn">{{n.name}}</span><span
  class="nh">{{n.have}}</span></div></div><div class="fpart" data-if="about && facts.sp.size > 0"><div
  class="fhead">{{spHead}}</div><div class="sps"><span class="sp" data-for="c : facts.sp" data-class-now="c.now"
  data-class-planned="c.planned">{{c.words}}</span></div></div><div class="fpart"
  data-if="about && facts.opens != ''"><div class="fhead">{{opensHead}}</div><div
  class="opens">{{facts.opens}}</div></div><div class="desc"><div class="dl" data-for="l : facts.desc"
  data-class-blank="l == ''">{{l}}</div></div><div class="path" data-if="about && facts.path != ''"
  data-class-dear="facts.dear">{{facts.path}}</div></div></div>
<div class="foot" data-class-two="pad && !tree" data-class-tall="plan && !tree && !pad"><div class="pts"
  data-class-free="free" data-class-planned="planned != ''"><span>{{points}}</span><span class="pln"
  data-if="planned != ''">{{planned}}</span></div><span class="drag" data-if="drag != ''">{{drag}}</span><div
  class="pads" data-if="pad"><div class="pad" data-for="p : padItems"><img data-attr-src="p.glyph"
  data-style-width="p.w + 'px'" data-style-height="p.h + 'px'"/><span>{{p.words}}</span></div></div><div
  class="pbtns" data-if="plan && !pad"><div class="fb" data-hit="reset"
  data-class-hot="over == 'reset'">{{resetWord}}</div><div class="fb go" data-hit="apply" data-class-on="applyOn"
  data-class-hot="over == 'apply'">{{applyWord}}</div></div></div>
</body></rml>)RML";

const std::string kDot = " \xC2\xB7 ";

// Its buttons and its bars: what the markup calls them, where the core keeps their boxes
struct Named {
    Part part;
    const char* word;
    panel::Box kw::Layout::*box;
};
constexpr Named kNamed[] = {{Part::Close, "close", &kw::Layout::close},
                            {Part::Plan, "planbtn", &kw::Layout::planButton},
                            {Part::ViewList, "viewlist", &kw::Layout::viewList},
                            {Part::ViewTree, "viewtree", &kw::Layout::viewTree},
                            {Part::Apply, "apply", &kw::Layout::apply},
                            {Part::Reset, "reset", &kw::Layout::reset},
                            {Part::BarV, "barv", &kw::Layout::scroll},
                            {Part::BarH, "barh", &kw::Layout::scrollH}};
// ... and a skill's small parts
struct OfSkill {
    Part part;
    const char* word;
    panel::Box kw::Cell::*box;
};
constexpr OfSkill kOfSkill[] = {{Part::None, "icon", &kw::Cell::icon},   {Part::Plus, "plus", &kw::Cell::plus},
                                {Part::Minus, "minus", &kw::Cell::minus}, {Part::Less, "less", &kw::Cell::less},
                                {Part::More, "more", &kw::Cell::more}};

template <class Names>
Rml::String wordOf(const Names& names, Part part) {
    for (const auto& n : names)
        if (n.part == part && part != Part::None) return n.word;
    return {};
}

FactsV factsOf(const kw::Data& d, const kw::Skill& k, const kw::Texts& t) {
    using std::to_string;
    FactsV f;
    f.name = k.name;
    f.learned = k.level > 0;
    f.planned = skillplan::extra(k) > 0;
    f.level = settings::fmt(t.levelOf, {to_string(k.level), to_string(std::max(k.most, k.level))});
    if (f.planned) f.level += kDot + settings::fmt(t.planned, {to_string(k.target)});
    if (k.lock != kw::Lock::Needs) f.info = kw::info(k, t);  // what it needs is told below
    for (const auto& [need, want] : k.req) {
        const kw::Skill* r = tv::find(d, need);
        const int have = r ? r->level : 0;
        f.needs.push_back({(r ? r->name : "#" + to_string(need)) + " " + to_string(want),
                           have >= want ? "\xE2\x9C\x93" : to_string(have) + "/" + to_string(want), have >= want});
    }
    for (size_t i = 0; i < k.spLevels.size(); ++i) {
        const int level = int(i) + 1;
        f.sp.push_back({to_string(level) + ": " + to_string(k.spLevels[i]), level == k.level,
                        level > k.level && level <= k.target});
    }
    for (const kw::Skill* o : kw::opens(d, k.id)) f.opens += (f.opens.empty() ? "" : ", ") + o->name;
    f.desc.assign(k.desc.begin(), k.desc.end());
    if (const int cost = k.level <= 0 && skillplan::byPoints(k) ? tv::pathCost(d, k.id) : 0; cost > 0) {
        f.path = settings::fmt(t.path, {k.name, to_string(cost)});
        f.dear = cost > d.points;
    }
    return f;
}

}  // namespace

const char* rml() { return kRml; }

void bind(Rml::DataModelConstructor& c, Model& m) {
    rows<NamedV>(c, "name", &NamedV::name, "on", &NamedV::on, "hot", &NamedV::hot);
    rows<SkillV>(c, "index", &SkillV::index, "icon", &SkillV::icon, "name", &SkillV::name, "level", &SkillV::level,
                 "learned", &SkillV::learned, "closed", &SkillV::closed, "planned", &SkillV::planned, "focus",
                 &SkillV::focus, "hot", &SkillV::hot, "plus", &SkillV::plus, "minus", &SkillV::minus, "over",
                 &SkillV::over, "info", &SkillV::info, "use", &SkillV::use, "less", &SkillV::less, "more",
                 &SkillV::more, "shut", &SkillV::shut, "last", &SkillV::last, "x", &SkillV::x, "y", &SkillV::y,
                 "chain", &SkillV::chain);
    rows<LinkV>(c, "x", &LinkV::x, "y", &LinkV::y, "w", &LinkV::w, "h", &LinkV::h, "on", &LinkV::on, "met",
                &LinkV::met);
    rows<NeedV>(c, "name", &NeedV::name, "have", &NeedV::have, "met", &NeedV::met);
    rows<SpV>(c, "words", &SpV::words, "now", &SpV::now, "planned", &SpV::planned);
    rows<PadV>(c, "glyph", &PadV::glyph, "words", &PadV::words, "w", &PadV::w, "h", &PadV::h);
    c.RegisterArray<std::vector<Rml::String>>();
    if (auto f = c.RegisterStruct<FactsV>())
        members(f, "name", &FactsV::name, "level", &FactsV::level, "info", &FactsV::info, "opens", &FactsV::opens,
                "path", &FactsV::path, "learned", &FactsV::learned, "planned", &FactsV::planned, "dear",
                &FactsV::dear, "needs", &FactsV::needs, "sp", &FactsV::sp, "desc", &FactsV::desc);
    if (auto b = c.RegisterStruct<BarV>()) members(b, "at", &BarV::at, "size", &BarV::size);
    c.Bind("base", &m.base);
    c.Bind("side", &m.side);
    c.Bind("ground", &m.ground);
    c.Bind("title", &m.title);
    c.Bind("hotkey", &m.hotkey);
    c.Bind("planWord", &m.planWord);
    c.Bind("listWord", &m.listWord);
    c.Bind("treeWord", &m.treeWord);
    c.Bind("notice", &m.notice);
    c.Bind("points", &m.points);
    c.Bind("planned", &m.planned);
    c.Bind("drag", &m.drag);
    c.Bind("applyWord", &m.applyWord);
    c.Bind("resetWord", &m.resetWord);
    c.Bind("needsHead", &m.needsHead);
    c.Bind("spHead", &m.spHead);
    c.Bind("opensHead", &m.opensHead);
    c.Bind("sideHint", &m.sideHint);
    c.Bind("over", &m.over);
    c.Bind("tree", &m.tree);
    c.Bind("plan", &m.plan);
    c.Bind("pad", &m.pad);
    c.Bind("free", &m.free);
    c.Bind("applyOn", &m.applyOn);
    c.Bind("about", &m.about);
    c.Bind("tabs", &m.tabs);
    c.Bind("choices", &m.choices);
    c.Bind("rows", &m.rows);
    c.Bind("nodes", &m.nodes);
    c.Bind("links", &m.links);
    c.Bind("sheetX", &m.sheetX);
    c.Bind("sheetY", &m.sheetY);
    c.Bind("facts", &m.facts);
    c.Bind("up", &m.up);
    c.Bind("level", &m.level);
    c.Bind("padItems", &m.padItems);
}

void fill(Model& m, const kw::Layout& L, const kw::Data& d, const kw::Show& sh, const kw::Texts& t,
          const Sources& from) {
    const float s = L.s;
    const kw::Tab* tab = kw::tabOf(d, L.tab);
    const int count = tab ? int(tab->skills.size()) : 0;
    const auto over = [&sh](Part part, int index) { return sh.hover == kw::Hit{part, index}; };
    m.base = 12 * s;
    m.side = float(kw::iconSide(s));
    m.title = t.title, m.hotkey = t.hotkey;
    m.planWord = t.plan, m.listWord = t.list, m.treeWord = t.tree;
    m.over = wordOf(kNamed, sh.hover.part);
    m.tree = sh.tree, m.plan = sh.plan, m.pad = sh.pad;
    m.notice = d.notice;
    m.tabs.clear();
    for (int i = 0; i < int(d.tabs.size()); ++i)
        m.tabs.push_back({d.tabs[size_t(i)].name, i == L.tab, over(Part::Tab, i) && i != L.tab});
    m.choices.clear();
    for (int i = 0; tab && tab->choices.size() > 1 && i < int(tab->choices.size()); ++i)
        m.choices.push_back({tab->choices[size_t(i)], i == tab->chosen, over(Part::Choice, i)});

    const auto one = [&](int index) {  // what a row and a node both show
        const kw::Skill& k = tab->skills[size_t(index)];
        SkillV v;
        v.index = index;
        if (k.icon && k.icon->width > 0) v.icon = from.icon(k.icon);
        v.name = k.name, v.level = kw::levelText(k);
        v.learned = k.level > 0, v.closed = k.lock != kw::Lock::None, v.planned = skillplan::extra(k) > 0;
        v.plus = kw::plusOn(d, k, sh.plan), v.minus = sh.plan && v.planned;
        v.over = sh.hover.index == index ? wordOf(kOfSkill, sh.hover.part) : Rml::String();
        v.hot = over(Part::Row, index) || !v.over.empty();
        return v;
    };
    m.rows.clear();
    for (int i = L.first; !sh.tree && i < L.first + L.shown; ++i) {
        if (i >= count) {
            m.rows.emplace_back();
            continue;
        }
        const kw::Skill& k = tab->skills[size_t(i)];
        SkillV v = one(i);
        v.info = kw::info(k, t);
        v.focus = sh.pad && i == sh.focus;
        v.shut = v.closed && (i == 0 || tab->skills[size_t(i) - 1].lock == kw::Lock::None);
        v.last = i + 1 == L.first + L.shown || i + 1 == count;
        if (kw::usable(k) && k.level > 1 && !sh.plan) {
            v.use = std::to_string(std::clamp(k.use, 1, k.level));
            v.less = k.use > 1, v.more = k.use < k.level;
        }
        m.rows.push_back(std::move(v));
    }

    const kw::Skill* about = sh.tree ? kw::skillAt(d, L.tab, kw::litOf(sh)) : nullptr;
    m.about = about != nullptr;
    m.facts = about ? factsOf(d, *about, t) : FactsV{};
    m.needsHead = t.needsHead, m.spHead = t.spByLevel, m.opensHead = t.unlocks, m.sideHint = t.sideHint;
    std::set<int> chain;
    if (about) chain = tv::chain(d, about->id), chain.insert(about->id);
    const auto chained = [&](int index) { return chain.count(tab->skills[size_t(index)].id) > 0; };
    m.nodes.clear();
    for (const tv::Node& n : L.plan.nodes) {
        SkillV v = one(n.index);
        v.x = n.box.x, v.y = n.box.y;
        v.focus = n.index == sh.focus;
        v.chain = chained(n.index);
        m.nodes.push_back(std::move(v));
    }
    m.links.clear();
    for (const tv::Link& l : L.plan.links) {
        const tv::Route r = tv::route(L.plan, l, s);
        const bool on = chained(l.to) && chained(l.from);
        const float half = (on ? 1.0f : 0.65f) * s;
        for (int i = 0; i + 1 < r.n; ++i)
            m.links.push_back({std::min(r.x[i], r.x[i + 1]) - half, std::min(r.y[i], r.y[i + 1]) - half,
                               std::abs(r.x[i + 1] - r.x[i]) + 2 * half, std::abs(r.y[i + 1] - r.y[i]) + 2 * half, on,
                               l.met});
    }
    m.sheetX = -L.scrollX, m.sheetY = -L.scrollY;
    const kw::Thumb up = kw::thumbOf(L, d, false), level = kw::thumbOf(L, d, true);
    m.up = {100 * up.at, 100 * up.size}, m.level = {100 * level.at, 100 * level.size};

    m.free = d.points > 0;
    m.points = kw::pointsText(d, t);
    m.planned = kw::plannedText(d, t);
    if (!m.planned.empty() && (sh.tree || sh.pad)) m.planned = "\xC2\xB7 " + m.planned;  // on one line with them
    m.drag = sh.plan || sh.pad ? std::string() : t.drag;
    m.applyWord = sh.applying ? t.applying : t.apply, m.resetWord = t.reset;
    m.applyOn = skillplan::cost(d) > 0 && !sh.applying;
    m.padItems.clear();
    if (!sh.pad) return;
    for (const kw::PadHint& hint : kw::padHints(d, sh, t)) {
        PadV v;
        v.h = std::round(17 * s);
        v.glyph = from.badge(int(hint.button), v.h, v.w);
        v.words = *hint.words;
        m.padItems.push_back(v);
    }
}

bool refit(Rml::ElementDocument* doc, kw::Layout& L) {
    if (!doc || !doc->IsVisible()) return false;
    const Places at(doc);  // 3.0.28-beta.34: one walk for them all
    const std::vector<Placed> head = at.of("title");
    const Rml::Vector2f size = doc->GetBox().GetSize(Rml::BoxArea::Border);
    if (head.empty() || size.x <= 0 || size.y <= 0) return false;
    L.w = int(std::ceil(size.x)), L.h = int(std::ceil(size.y));
    L.glass = {0, 0, size.x, size.y};
    L.title = {0, 0, size.x, head.front().box.y + head.front().box.h};
    for (const Named& n : kNamed)
        if (const std::vector<Placed> p = at.of(n.word); !p.empty()) L.*n.box = p.front().box;
    if (const std::vector<Placed> p = at.of("view"); !p.empty()) L.view.x = p.front().box.x, L.view.y = p.front().box.y;
    for (const Placed& p : at.of("tab")) L.tabs.push_back(p.box);
    for (const Placed& p : at.of("choice")) L.choices.push_back(p.box);
    for (const Placed& p : at.of("row")) L.cells.push_back({p.index, p.box, {}, {}, {}, {}, {}});
    for (const OfSkill& n : kOfSkill)
        for (const Placed& p : at.of(n.word))
            for (kw::Cell& c : L.cells)
                if (c.index == p.index) c.*n.box = p.box;
    return true;
}

}  // namespace uagfx::uikit::skills
