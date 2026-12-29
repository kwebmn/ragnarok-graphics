#include "uikit/item_grid_live.hpp"
#include "core/ui_theme.hpp"

#include <RmlUi/Core.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "uikit/hits.hpp"

namespace uagfx::uikit::itemgrid {
namespace {

namespace iw = uagfx::itemwin;

const char* kRml = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw igl" data-style-font-size="base + 'px'" data-style-background-color="ground"
  data-style-width="bodyW + 'rem'">
<div class="head" data-hit="title"><span class="title">{{title}}</span><span class="hk">{{hotkey}}</span><div
  class="x" data-hit="close" data-class-hot="closeHot"><span class="cxa"></span><span class="cxb"></span></div></div>
<div class="ibody"><div class="tabs" data-hit="tabsrow"><div class="tab" data-for="t, i : tabs" data-hit="tab"
  data-attr-data-index="i" data-class-on="t.on" data-class-hot="t.hot"><img data-if="t.icon != ''"
  data-attr-src="t.icon"/><span class="tip" data-if="t.hot">{{t.name}}</span><span
  class="new" data-if="t.fresh != ''">{{t.fresh}}</span></div></div><div class="imain">
<div class="search" data-hit="search" data-class-typing="typing"><img data-if="searchIcon != ''"
  data-attr-src="searchIcon"/><span class="q" data-if="query != ''">{{query}}</span><span class="caret"
  data-if="caret"></span><span class="q qh" data-if="hint != ''">{{hint}}</span></div>
<div class="gridbox" data-hit="grid" data-style-width="gridW + 'rem'" data-style-height="gridH + 'rem'"><div
  class="grid" data-style-width="gridInner + 'rem'"><div class="cell" data-for="c : cells" data-hit="cellbox"
  data-attr-data-index="c.index" data-class-hot="c.hot" data-class-thing="c.hit == 'cell'"
  data-class-picked="c.picked"><div class="flash"
  data-if="c.flash > 0" data-style-opacity="c.flash"></div><img data-if="c.icon != ''" data-attr-src="c.icon"
  data-style-width="c.iconW + 'px'" data-style-height="c.iconH + 'px'" data-style-opacity="c.op"/><span class="cnt"
  data-if="c.count != ''">{{c.count}}</span><span class="ref" data-if="c.refine != ''">{{c.refine}}</span><span
  data-if="c.mark != ''" data-attr-class="c.markCls">{{c.mark}}</span><span class="fresh"
  data-if="c.fresh != ''">{{c.fresh}}</span><span class="ele" data-if="c.ele != '#00000000'"
  data-style-background-color="c.ele"></span><img class="star" data-if="c.star != '' && starIcon != ''"
  data-class-on="c.starOn" data-attr-src="c.starOn ? starOnIcon : starIcon"/><div class="ring" data-if="c.ring > 0"
  data-style-opacity="c.ring"></div><span class="rise" data-if="c.rising != ''" data-style-color="c.risingColour"
  data-style-margin-top="((-4 - c.rise) / 12) + 'rem'">{{c.rising}}</span></div></div>
<div class="thumb" data-if="scrollable" data-style-top="thumbTop + '%'" data-style-height="thumbH + '%'"></div>
<div class="drop" data-if="dropping"></div></div></div></div>
<div class="keys" data-if="keys != ''">{{keys}}</div>
<div class="acts" data-if="acts.size > 0"><div class="act" data-for="a, i : acts" data-hit="act"
  data-attr-data-index="i" data-class-on="a.on" data-class-hot="a.hot">{{a.name}}</div></div>
<div class="foot" data-hit="footer"><span class="pk" data-hit="picked"
  data-if="pickedText != ''">{{pickedText}}</span><span
  class="also" data-if="also != ''">{{also}}</span><span class="w"
  data-if="also == ''">{{weightWord}}</span><div class="bar" data-hit="bar" data-if="bar"><div
  data-attr-class="'fill ' + tone" data-style-width="fill + '%'"></div></div><span class="wt"
  data-if="weightText != '' && also == ''">{{weightText}}</span><span class="z"
  data-if="zeny != '' && also == ''">{{zeny}}</span></div>
<div class="tip" data-hit="tip" data-if="tip" data-style-left="tipX + 'px'" data-style-top="tipY + 'px'"><div
  class="t1" data-style-color="tipColour">{{tip1}}</div><div class="t2">{{tip2}}</div><div class="t3"
  data-if="tip3 != ''">{{tip3}}</div><div class="t6" data-if="tip6 != ''">{{tip6}}</div><div class="t7"
  data-if="tip7 != ''">{{tip7}}</div><div
  class="t4" data-if="tip4 != ''">{{tip4}}</div><div
  class="t5" data-if="tip5 != ''">{{tip5}}</div></div>
</body></rml>)RML";

constexpr uint32_t kTipName = 0xEEF2F8;  // 3.0.18-beta.144: the tip's name without an element

uint32_t toward(uint32_t from, uint32_t to, float t) {
    uint32_t out = 0;
    for (int sh = 0; sh <= 16; sh += 8) {
        const float a = float((from >> sh) & 0xFF), b = float((to >> sh) & 0xFF);
        out |= uint32_t(a + (b - a) * t * t) << sh;
    }
    return out;
}

std::string hex(uint32_t rgb) {  // 3.0.24-beta.19: in the item windows' theme
    char b[16];
    std::snprintf(b, sizeof b, "#%06x", unsigned(uitheme::paint(rgb, uitheme::Group::Items) & 0xFFFFFF));
    return b;
}

}  // namespace

const char* rml() { return kRml; }

namespace {

bool same(const ActV& a, const ActV& b) { return a.name == b.name && a.on == b.on && a.hot == b.hot; }

bool same(const TabV& a, const TabV& b) {
    return a.name == b.name && a.fresh == b.fresh && a.on == b.on && a.hot == b.hot && a.icon == b.icon;
}

bool same(const CellV& a, const CellV& b) {
    return a.index == b.index && a.hit == b.hit && a.icon == b.icon && a.count == b.count && a.refine == b.refine &&
           a.mark == b.mark && a.markCls == b.markCls && a.fresh == b.fresh && a.star == b.star &&
           a.rising == b.rising && a.risingColour == b.risingColour && a.ele == b.ele && a.picked == b.picked &&
           a.hot == b.hot && a.starOn == b.starOn && a.op == b.op && a.iconW == b.iconW && a.iconH == b.iconH &&
           a.flash == b.flash && a.ring == b.ring && a.rise == b.rise;
}

template <class T>
bool sameList(const std::vector<T>& a, const std::vector<T>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (!same(a[i], b[i])) return false;
    return true;
}

}  // namespace

std::vector<const char*> changed(const Model& was, const Model& now) {
    std::vector<const char*> out;
    const auto field = [&](const char* name, const auto& a, const auto& b) {
        if (!(a == b)) out.push_back(name);
    };
    field("ground", was.ground, now.ground);
    field("base", was.base, now.base);
    field("bodyW", was.bodyW, now.bodyW);  // 3.0.24-beta.48: its own columns and rows
    field("gridW", was.gridW, now.gridW);
    field("gridH", was.gridH, now.gridH);
    field("gridInner", was.gridInner, now.gridInner);
    field("title", was.title, now.title);
    field("hotkey", was.hotkey, now.hotkey);
    field("query", was.query, now.query);
    field("hint", was.hint, now.hint);
    field("keys", was.keys, now.keys);  // 3.0.24-beta.20
    field("starIcon", was.starIcon, now.starIcon);
    field("starOnIcon", was.starOnIcon, now.starOnIcon);
    field("searchIcon", was.searchIcon, now.searchIcon);
    field("also", was.also, now.also);
    field("weightWord", was.weightWord, now.weightWord);
    field("weightText", was.weightText, now.weightText);
    field("zeny", was.zeny, now.zeny);
    field("tone", was.tone, now.tone);
    field("typing", was.typing, now.typing);
    field("caret", was.caret, now.caret);
    field("bar", was.bar, now.bar);
    field("dropping", was.dropping, now.dropping);
    field("scrollable", was.scrollable, now.scrollable);
    field("tip", was.tip, now.tip);
    field("closeHot", was.closeHot, now.closeHot);
    field("fill", was.fill, now.fill);
    field("thumbTop", was.thumbTop, now.thumbTop);
    field("thumbH", was.thumbH, now.thumbH);
    field("tipX", was.tipX, now.tipX);
    field("tipY", was.tipY, now.tipY);
    field("tip1", was.tip1, now.tip1);
    field("pickedText", was.pickedText, now.pickedText);
    field("tipColour", was.tipColour, now.tipColour);
    field("tip2", was.tip2, now.tip2);
    field("tip3", was.tip3, now.tip3);
    field("tip4", was.tip4, now.tip4);
    field("tip5", was.tip5, now.tip5);  // 3.0.25-beta.23
    field("tip6", was.tip6, now.tip6);  // 3.0.27-beta.13
    field("tip7", was.tip7, now.tip7);
    if (!sameList(was.tabs, now.tabs)) out.push_back("tabs");
    if (!sameList(was.acts, now.acts)) out.push_back("acts");  // 3.0.24-beta.51
    if (!sameList(was.cells, now.cells)) out.push_back("cells");
    return out;
}

void bind(Rml::DataModelConstructor& c, Model& m) {
    if (auto a = c.RegisterStruct<ActV>()) {  // 3.0.24-beta.51
        a.RegisterMember("name", &ActV::name);
        a.RegisterMember("on", &ActV::on);
        a.RegisterMember("hot", &ActV::hot);
    }
    c.RegisterArray<std::vector<ActV>>();
    c.Bind("acts", &m.acts);
    if (auto t = c.RegisterStruct<TabV>()) {
        t.RegisterMember("name", &TabV::name);
        t.RegisterMember("fresh", &TabV::fresh);
        t.RegisterMember("on", &TabV::on);
        t.RegisterMember("hot", &TabV::hot);
        t.RegisterMember("icon", &TabV::icon);  // 3.0.24-beta.50
    }
    if (auto e = c.RegisterStruct<CellV>()) {
        e.RegisterMember("index", &CellV::index);
        e.RegisterMember("hit", &CellV::hit);
        e.RegisterMember("icon", &CellV::icon);
        e.RegisterMember("count", &CellV::count);
        e.RegisterMember("refine", &CellV::refine);
        e.RegisterMember("mark", &CellV::mark);
        e.RegisterMember("markCls", &CellV::markCls);
        e.RegisterMember("fresh", &CellV::fresh);
        e.RegisterMember("star", &CellV::star);
        e.RegisterMember("rising", &CellV::rising);
        e.RegisterMember("risingColour", &CellV::risingColour);
        e.RegisterMember("ele", &CellV::ele);
        e.RegisterMember("picked", &CellV::picked);
        e.RegisterMember("hot", &CellV::hot);
        e.RegisterMember("starOn", &CellV::starOn);
        e.RegisterMember("op", &CellV::op);
        e.RegisterMember("iconW", &CellV::iconW);
        e.RegisterMember("iconH", &CellV::iconH);
        e.RegisterMember("flash", &CellV::flash);
        e.RegisterMember("ring", &CellV::ring);
        e.RegisterMember("rise", &CellV::rise);
    }
    c.RegisterArray<std::vector<TabV>>();
    c.RegisterArray<std::vector<CellV>>();
    c.Bind("ground", &m.ground);
    c.Bind("base", &m.base);
    c.Bind("title", &m.title);
    c.Bind("hotkey", &m.hotkey);
    c.Bind("query", &m.query);
    c.Bind("hint", &m.hint);
    c.Bind("keys", &m.keys);  // 3.0.24-beta.20
    c.Bind("starIcon", &m.starIcon);
    c.Bind("starOnIcon", &m.starOnIcon);
    c.Bind("searchIcon", &m.searchIcon);
    c.Bind("also", &m.also);
    c.Bind("weightWord", &m.weightWord);
    c.Bind("weightText", &m.weightText);
    c.Bind("zeny", &m.zeny);
    c.Bind("tone", &m.tone);
    c.Bind("typing", &m.typing);
    c.Bind("caret", &m.caret);
    c.Bind("bar", &m.bar);
    c.Bind("dropping", &m.dropping);
    c.Bind("scrollable", &m.scrollable);
    c.Bind("tip", &m.tip);
    c.Bind("closeHot", &m.closeHot);
    c.Bind("fill", &m.fill);
    c.Bind("thumbTop", &m.thumbTop);
    c.Bind("thumbH", &m.thumbH);
    c.Bind("tipX", &m.tipX);
    c.Bind("tipY", &m.tipY);
    c.Bind("tip1", &m.tip1);
    c.Bind("pickedText", &m.pickedText);
    c.Bind("tipColour", &m.tipColour);
    c.Bind("tip2", &m.tip2);
    c.Bind("tip3", &m.tip3);
    c.Bind("tip4", &m.tip4);
    c.Bind("tip5", &m.tip5);
    c.Bind("tip6", &m.tip6);  // 3.0.27-beta.13 (idea 18): the bonuses better and worse
    c.Bind("tip7", &m.tip7);
    c.Bind("tabs", &m.tabs);
    c.Bind("cells", &m.cells);
    c.Bind("bodyW", &m.bodyW);  // 3.0.24-beta.48
    c.Bind("gridW", &m.gridW);
    c.Bind("gridH", &m.gridH);
    c.Bind("gridInner", &m.gridInner);
}

void fill(Model& m, const iw::Layout& L, const std::vector<iw::Item>& items, const std::vector<int>& shown,
          const iw::Show& sh, const iw::Texts& t, const Source& src) {
    m.base = 12 * (L.s > 0 ? L.s : 1);
    m.title = t.title;
    m.keys = t.keys;  // 3.0.24-beta.20
    m.hotkey = t.hotkey;
    int fresh[iw::kTabs] = {};
    for (const iw::Item& it : items)
        if (it.fresh) ++fresh[int(iw::tabOf(it.type))];
    m.tabs.resize(iw::kTabs);
    for (int i = 0; i < iw::kTabs; ++i) {
        TabV& v = m.tabs[size_t(i)];
        v.name = t.tabs[i];
        v.icon = size_t(i) < m.tabIcons.size() ? m.tabIcons[size_t(i)] : Rml::String();  // 3.0.24-beta.50
        v.fresh = fresh[i] > 0 ? std::to_string(fresh[i]) : "";
        v.on = i == int(sh.tab);
        v.hot = i == sh.hoverTab;
    }
    m.closeHot = sh.hoverClose;
    m.typing = sh.typing;
    m.caret = sh.typing && sh.caretOn;
    m.query = sh.search;
    m.hint = sh.search.empty() && !sh.typing ? t.search : "";
    const int columns = std::max(1, L.columns), count = columns * std::max(1, L.rows);
    {  // 3.0.24-beta.48: the widths for its own columns and rows (rem: a cell 4, the gap 0.6667, the rest 8)
        constexpr float kCell = 4.0f, kGap = 0.6667f;
        m.gridW = float(columns) * kCell + float(columns - 1) * kGap;
        m.gridH = float(std::max(1, L.rows)) * kCell + float(std::max(1, L.rows) - 1) * kGap;
        m.gridInner = float(columns) * (kCell + kGap) + 0.1667f;
        m.bodyW = m.gridW + 8.0f;
    }
    m.cells.assign(size_t(count), CellV{});  // the same count always: RmlUi's lists never shrink under it
    for (int i = 0; i < count; ++i) {
        CellV& c = m.cells[size_t(i)];
        const int at = i + sh.scroll * columns;
        c.index = at;
        c.hot = at == sh.hover;
        if (at >= int(shown.size())) continue;
        const iw::Item& it = items[size_t(shown[size_t(at)])];
        c.hit = "cell";
        if (it.icon && it.icon->width > 0) {
            c.icon = src(it.icon);
            c.iconW = float(it.icon->width);
            c.iconH = float(it.icon->height);
            c.op = it.identified ? 1.0f : 0.45f;
        }
        if (it.count > 1) c.count = iw::grouped(it.count);
        if (it.refine > 0) c.refine = "+" + std::to_string(it.refine);
        if (!it.identified) c.mark = "?", c.markCls = "mk q";
        else if (it.worn) c.mark = "E", c.markCls = "mk e";  // 3.0.11-beta.118: the arrows worn
        if (it.fresh && !t.fresh.empty()) c.fresh = t.fresh;
        c.ele = it.elementRgb ? hex(it.elementRgb) : "#00000000";  // 3.0.18-beta.144
        c.picked = std::find(sh.picked.begin(), sh.picked.end(), it.index) != sh.picked.end();  // 3.0.18-beta.155
        // 3.0.24-beta.20: a flag now - the star a drawn picture (starIcon / starOnIcon), no letter the font lacks
        if (it.starred) c.star = "on", c.starOn = true;
        else if (at == sh.hover) c.star = "offer";
    }
    for (const iw::Flash& f : sh.flashes) {  // a use answering in its cell: gold fading, its word rising
        for (int i = 0; i < count && size_t(i) < L.cells.size(); ++i) {
            const panel::Box& b = L.cells[size_t(i)];
            if (std::fabs(b.x - f.cell.x) >= 1 || std::fabs(b.y - f.cell.y) >= 1) continue;
            CellV& c = m.cells[size_t(i)];
            const float k = std::clamp(f.t, 0.0f, 1.0f), fade = 1 - k;
            c.flash = fade;
            c.ring = 0.95f * fade;
            if (c.hit != "cell" && f.icon && f.icon->width > 0) {
                c.icon = src(f.icon);
                c.iconW = float(f.icon->width);
                c.iconH = float(f.icon->height);
                c.op = fade * fade;
            }
            if (!f.label.empty()) {
                c.rising = f.label;
                c.rise = 22 * k;
                c.risingColour = hex(toward(f.rgb, 0x10141C, k));
            }
        }
    }
    const int rows = int((shown.size() + size_t(columns) - 1) / size_t(columns));
    m.scrollable = rows > L.rows;
    if (m.scrollable) {
        m.thumbH = 100.0f * float(L.rows) / float(rows);
        m.thumbTop = (100 - m.thumbH) * float(sh.scroll) / float(rows - L.rows);
    }
    m.dropping = sh.dropping;
    m.also = sh.also;
    m.weightWord = t.weight;
    m.bar = sh.also.empty();
    m.weightText.clear();
    if (sh.weightMost > 0) {
        const int percent = int(int64_t(sh.weight) * 100 / sh.weightMost);
        m.weightText = iw::grouped(sh.weight) + " / " + iw::grouped(sh.weightMost) + " \xC2\xB7 " +
                       std::to_string(percent) + " %";
    }
    const float share = sh.weightMost > 0 ? std::clamp(float(sh.weight) / float(sh.weightMost), 0.0f, 1.0f) : 0.0f;
    m.fill = 100 * share;
    m.tone = (sh.overweight >= 0 ? sh.overweight == 2 : share >= 0.9f)   ? "red"
             : (sh.overweight >= 0 ? sh.overweight == 1 : share >= 0.5f) ? "gold"
                                                                         : "green";
    m.zeny = sh.zeny >= 0 ? iw::grouped(sh.zeny) + " z" : "";
    m.pickedText = sh.pickedText;  // 3.0.18-beta.155
    m.tip = sh.tip && sh.hover >= 0 && sh.hover < int(shown.size());
    m.tipColour = hex(kTipName);
    if (m.tip) {
        const iw::Item& it = items[size_t(shown[size_t(sh.hover)])];
        m.tip1 = iw::tipFirst(it);
        m.tipColour = hex(it.elementRgb ? it.elementRgb : kTipName);
        m.tip2 = iw::tipSecond(it, t);
        m.tip3 = it.compare;
        m.tip6 = it.gains;  // 3.0.27-beta.13 (idea 18)
        m.tip7 = it.losses;
        m.tip4 = it.market;
        m.tip5 = it.chance;  // 3.0.25-beta.23: the blacksmith's chance
    }
}

bool refit(Rml::ElementDocument* doc, iw::Layout& L) {
    if (!doc || !doc->IsVisible()) return false;
    const Places at(doc);  // 3.0.28-beta.34: one walk for them all
    const std::vector<Placed> cells = at.of("cellbox");
    const size_t count = size_t(std::max(1, L.columns) * std::max(1, L.rows));
    if (cells.size() != count) return false;
    const Rml::Vector2f size = doc->GetBox().GetSize(Rml::BoxArea::Border);
    if (size.x <= 0 || size.y <= 0) return false;
    const auto one = [&](const char* part, panel::Box& to) {
        const std::vector<Placed> p = at.of(part);
        to = p.empty() ? panel::Box{} : p.front().box;
    };
    L.glass = panel::Box{0, 0, size.x, size.y};
    L.w = int(std::ceil(size.x));
    L.h = int(std::ceil(size.y));
    one("title", L.title);
    L.title = panel::Box{0, 0, size.x, L.title.y + L.title.h};  // the whole band over the tabs
    one("close", L.close);
    one("tabsrow", L.tabsRow);
    one("search", L.search);
    one("grid", L.grid);
    one("footer", L.footer);
    one("bar", L.bar);
    one("picked", L.picked);  // 3.0.18-beta.155
    const std::vector<Placed> tabs = at.of("tab");
    L.tabs.clear();
    for (const Placed& t : tabs) L.tabs.push_back(t.box);
    L.cells.clear();
    for (const Placed& c : cells) L.cells.push_back(c.box);
    L.acts.clear();  // 3.0.24-beta.51: the window's own buttons
    for (const Placed& a : at.of("act")) L.acts.push_back(a.box);
    return true;
}

void placeTip(Rml::ElementDocument* doc, Model& m, const iw::Layout& L, int cell) {
    if (!m.tip || cell < 0 || cell >= int(L.cells.size())) return;
    const float s = L.s > 0 ? L.s : 1;
    const std::vector<Placed> tip = placesOf(doc, "tip");  // its size as laid out last (the first frame: a guess)
    const float w = tip.empty() ? 220 * s : tip.front().box.w, h = tip.empty() ? 44 * s : tip.front().box.h;
    const panel::Box& c = L.cells[size_t(cell)];
    m.tipX = std::round(std::clamp(c.x + c.w / 2 - w / 2, 6 * s, std::max(6 * s, float(L.w) - w - 6 * s)));
    const bool under = c.y - h - 6 * s < L.grid.y;
    m.tipY = std::round(under ? c.y + c.h + 6 * s : c.y - h - 6 * s);
}

}  // namespace uagfx::uikit::itemgrid
