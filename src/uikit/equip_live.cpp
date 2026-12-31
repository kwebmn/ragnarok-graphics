#include "uikit/equip_live.hpp"

#include <RmlUi/Core.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/item_elements.hpp"
#include "core/settings/strings.hpp"
#include "core/ui_theme.hpp"
#include "uikit/hits.hpp"
#include "uikit/model.hpp"

namespace uagfx::uikit::equip {
namespace {

namespace ew = uagfx::equipwin;
using ew::Part;

const char* kRml = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw eql" data-style-font-size="base + 'px'" data-style-background-color="ground">
<div class="head" data-hit="title"><span class="title">{{title}}</span><span class="hk">{{hotkey}}</span></div>
<div class="x" data-hit="close" data-class-hot="closeHot"><span class="cxa"></span><span class="cxb"></span></div>
<div class="cols">
<div class="col left"><div class="slot" data-for="sl : left" data-hit="slot" data-attr-data-index="sl.index"
  data-class-hot="sl.hot" data-class-focus="sl.focus" data-class-fits="sl.fits"><div
  class="tile"><img data-if="sl.icon != ''" data-attr-src="sl.icon"
  data-style-width="sl.iconW + 'px'" data-style-height="sl.iconH + 'px'" data-style-opacity="sl.op"/></div><div
  class="txt"><div class="lbl">{{sl.label}}</div><div class="nm" data-class-worn="sl.worn"
  data-class-spill="sl.spill"><span data-if="!sl.element">{{sl.name}}</span><span data-if="sl.element"
  data-style-color="sl.ele">{{sl.name}}</span><span class="dot" data-for="d : sl.dots"
  data-class-card="d > 0"></span></div></div></div></div>
<div class="centre"><div class="stage"><img data-if="hero != ''" data-attr-src="hero"
  data-style-width="heroW + 'px'" data-style-height="heroH + 'px'"/><div class="turn"
  data-if="turns || mountOff != ''"><span
  class="tb" data-if="turns" data-hit="turnleft" data-class-hot="turnHot == 0"><span class="chv l"></span></span><span
  class="mi"
  data-if="mountOff != ''" data-hit="mountoff" data-class-hot="mountHot"><img data-if="mountIcon != ''"
  data-attr-src="mountIcon" data-style-width="mountIconSide + 'px'"
  data-style-height="mountIconSide + 'px'"/></span><span
  class="tb" data-if="turns" data-hit="turnright" data-class-hot="turnHot == 1"><span
  class="chv r"></span></span></div><div class="mtip"
  data-if="mountHot && !mountAsk"><span class="tp">{{mountOff}}</span></div><div class="mtip"
  data-if="mountAsk"><div class="ask"><span class="aq">{{mountOff}}?</span><div class="ab"><span class="ay"
  data-hit="mountyes" data-class-hot="askHot == 0">{{askYes}}</span><span class="an" data-hit="mountno"
  data-class-hot="askHot == 1">{{askNo}}</span></div></div></div></div>
<div class="picks" data-if="picking" data-hit="picklist"><div class="ptitle"><span class="ptw">{{pickTitle}}</span><span
  class="pcnt">{{pickCount}}</span></div><div class="pnone"
  data-if="picks.size == 0">{{pickNone}}</div><div class="pick" data-for="p : picks" data-hit="pick"
  data-attr-data-index="p.index" data-class-hot="p.hot" data-class-focus="p.focus"><div class="pic"><img
  data-if="p.icon != ''" data-attr-src="p.icon" data-style-width="p.iconW + 'px'"
  data-style-height="p.iconH + 'px'"/></div><span class="pn">{{p.name}}</span></div></div></div>
<div class="col right"><div class="slot" data-for="sl : right" data-hit="slot" data-attr-data-index="sl.index"
  data-class-hot="sl.hot" data-class-focus="sl.focus" data-class-fits="sl.fits"><div
  class="tile"><img data-if="sl.icon != ''" data-attr-src="sl.icon"
  data-style-width="sl.iconW + 'px'" data-style-height="sl.iconH + 'px'" data-style-opacity="sl.op"/></div><div
  class="txt"><div class="lbl">{{sl.label}}</div><div class="nm" data-class-worn="sl.worn"
  data-class-spill="sl.spill"><span class="dot" data-for="d : sl.dots" data-class-card="d > 0"></span><span
  data-if="!sl.element">{{sl.name}}</span><span data-if="sl.element"
  data-style-color="sl.ele">{{sl.name}}</span></div></div></div></div>
</div>
<div class="ammorow"><div class="slot ammo" data-hit="slot" data-attr-data-index="ammo.index" data-class-hot="ammo.hot"
  data-class-focus="ammo.focus" data-class-fits="ammo.fits"><div class="tile"><img
  data-if="ammo.icon != ''" data-attr-src="ammo.icon"
  data-style-width="ammo.iconW + 'px'" data-style-height="ammo.iconH + 'px'" data-style-opacity="ammo.op"/></div><div
  class="txt"><div class="lbl">{{ammo.label}}</div><div class="nm" data-class-worn="ammo.worn">{{ammo.name}}</div>
</div></div></div>
<div class="sets"><div class="setshead"><span class="sht">{{setsTitle}}</span><span
  class="setsnote">{{setsNote}}</span></div><div class="setrow" data-for="r, i : setRows" data-class-on="r.on"
  data-class-focus="r.focus"><span
  class="sn">{{r.number}}</span><div class="sicons"><span class="si" data-for="ic : r.icons"><img
  data-attr-src="ic.src" data-style-width="ic.w + 'px'" data-style-height="ic.h + 'px'"/></span></div><span
  class="stx" data-class-empty="!r.saved">{{r.things}}</span><span class="sbtn put" data-if="r.saved && !r.on"
  data-hit="setput" data-attr-data-index="i" data-class-hot="r.hot == 0">{{putWord}}</span><span class="sbtn worn"
  data-if="r.on">{{wornWord}}</span><span class="sbtn keep" data-hit="setkeep" data-attr-data-index="i"
  data-class-hot="r.hot == 1">{{keepWord}}</span><span class="sbtn clr" data-if="r.saved" data-hit="setclear"
  data-attr-data-index="i" data-class-hot="r.hot == 2">{{clearWord}}</span></div></div>
<div class="foot"><span class="cards">{{cards}}</span><span class="drag"
  data-if="!pad">{{drag}}</span><div class="pads" data-if="pad"><div class="pad" data-for="p : padItems"><img
  data-attr-src="p.glyph" data-style-width="p.w + 'px'" data-style-height="p.h + 'px'"/><span>{{p.words}}</span></div>
</div></div>
</body></rml>)RML";

template <class Thing>
std::string named(const Thing& t) {
    return t.refine > 0 ? "+" + std::to_string(t.refine) + " " + t.name : t.name;
}

}  // namespace

const char* rml() { return kRml; }

void bind(Rml::DataModelConstructor& c, Model& m) {
    rows<SetIconV>(c, "src", &SetIconV::src, "w", &SetIconV::w, "h", &SetIconV::h);  // before the row that holds them
    rows<SetRowV>(c, "number", &SetRowV::number, "things", &SetRowV::things, "icons", &SetRowV::icons, "saved",
                  &SetRowV::saved, "on", &SetRowV::on, "hot", &SetRowV::hot, "focus", &SetRowV::focus);
    c.RegisterArray<std::vector<int>>();
    rows<SlotV>(c, "index", &SlotV::index, "icon", &SlotV::icon, "label", &SlotV::label, "name", &SlotV::name, "worn",
                &SlotV::worn, "spill", &SlotV::spill, "hot", &SlotV::hot, "focus", &SlotV::focus, "fits",
                &SlotV::fits, "op", &SlotV::op, "iconW", &SlotV::iconW, "iconH", &SlotV::iconH, "dots", &SlotV::dots,
                "element", &SlotV::element, "ele", &SlotV::ele);
    rows<PickV>(c, "index", &PickV::index, "icon", &PickV::icon, "name", &PickV::name, "hot", &PickV::hot, "focus",
                &PickV::focus, "iconW", &PickV::iconW, "iconH", &PickV::iconH);
    rows<PadV>(c, "glyph", &PadV::glyph, "words", &PadV::words, "w", &PadV::w, "h", &PadV::h);
    c.Bind("base", &m.base);
    c.Bind("ground", &m.ground);
    c.Bind("title", &m.title);
    c.Bind("hotkey", &m.hotkey);
    c.Bind("closeHot", &m.closeHot);
    c.Bind("left", &m.left);
    c.Bind("right", &m.right);
    c.Bind("ammo", &m.ammo);
    c.Bind("hero", &m.hero);
    c.Bind("heroW", &m.heroW);
    c.Bind("heroH", &m.heroH);
    c.Bind("turns", &m.turns);
    c.Bind("turnHot", &m.turnHot);
    c.Bind("mountOff", &m.mountOff);
    c.Bind("mountHot", &m.mountHot);
    c.Bind("mountIcon", &m.mountIcon);
    c.Bind("mountIconSide", &m.mountIconSide);
    c.Bind("mountAsk", &m.mountAsk);
    c.Bind("askHot", &m.askHot);
    c.Bind("askYes", &m.askYes);
    c.Bind("askNo", &m.askNo);
    c.Bind("picking", &m.picking);
    c.Bind("picks", &m.picks);
    c.Bind("pickTitle", &m.pickTitle);
    c.Bind("pickNone", &m.pickNone);
    c.Bind("pickCount", &m.pickCount);
    c.Bind("setRows", &m.setRows);
    c.Bind("setsTitle", &m.setsTitle);
    c.Bind("setsNote", &m.setsNote);
    c.Bind("putWord", &m.putWord);
    c.Bind("wornWord", &m.wornWord);
    c.Bind("keepWord", &m.keepWord);
    c.Bind("clearWord", &m.clearWord);
    c.Bind("cards", &m.cards);
    c.Bind("drag", &m.drag);
    c.Bind("pad", &m.pad);
    c.Bind("padItems", &m.padItems);
}

void fill(Model& m, const ew::Data& d, const ew::Show& sh, const ew::Texts& t, float scale, const Sources& from) {
    const auto over = [&sh](Part part, int index = -1) { return sh.hover == ew::Hit{part, index}; };
    const auto pictured = [&from](auto& v, const panel::Picture* icon) {
        if (!icon || icon->width <= 0) return;
        v.icon = from.icon(icon);
        v.iconW = float(icon->width), v.iconH = float(icon->height);
    };
    m.base = 12 * scale;
    m.title = t.title;
    m.hotkey = t.hotkey;
    m.closeHot = over(Part::Close);

    const auto slot = [&](int i) {
        const ew::Worn& w = d.slots[i];
        SlotV v;
        v.index = i;
        v.label = t.labels[i];
        v.name = t.empty;
        v.hot = over(Part::Slot, i);
        v.focus = sh.pad && i == sh.focus;
        v.fits = (sh.dropFits >> i & 1u) != 0;
        if (w.index <= 0) return v;
        v.worn = true;
        v.spill = w.spill;
        v.name = named(w);
        pictured(v, w.icon);
        if (w.element > 0) {
            v.element = true;
            char colour[8];
            std::snprintf(colour, sizeof colour, "#%06x",
                          unsigned(uitheme::paint(itemelements::colour(w.element), uitheme::Group::Items)));
            v.ele = colour;
        }
        if (w.spill) {  // 3.0.24-beta.47 (the audit 28.11: «Щит: +6 Cross Bow»): the other place a thing takes says so
            v.op = 0.4f;
            v.name = settings::fmt(t.takenBy, {v.name});
            return v;
        }
        if (!w.chance.empty()) v.label += " \xC2\xB7 " + w.chance;
        if (i == ew::Ammo && w.count > 0) v.name += " \xC3\x97" + std::to_string(w.count);
        for (int n = 0; n < std::min(w.slots, 4); ++n) v.dots.push_back(w.cards[n] > 0 ? 1 : 0);
        return v;
    };
    m.left.clear();
    m.right.clear();
    for (const int i : ew::kLeftColumn) m.left.push_back(slot(i));
    for (const int i : ew::kRightColumn) m.right.push_back(slot(i));
    m.ammo = slot(ew::Ammo);

    m.hero.clear();
    m.heroW = m.heroH = 0;
    if (d.figure && d.figure->width > 0) {  // whole in its place, a small one no larger than it is
        const float w = float(d.figure->width), h = float(d.figure->height);
        const float k = std::min({1.0f, 150 * scale / w, 210 * scale / h});
        m.hero = from.icon(d.figure);
        m.heroW = std::round(w * k), m.heroH = std::round(h * k);
    }
    m.turns = d.turns;
    m.turnHot = over(Part::TurnLeft) ? 0 : over(Part::TurnRight) ? 1 : -1;
    m.mountOff = d.mount == ew::Mount::None ? std::string() : t.mountOff[int(d.mount)];
    m.mountHot = over(Part::Mount);
    m.mountIconSide = std::max(8.0f, std::round(16 * scale));
    m.mountIcon = m.mountOff.empty() ? std::string() : from.mount(int(m.mountIconSide));
    m.mountAsk = sh.asked && !m.mountOff.empty();
    m.askHot = over(Part::MountYes) ? 0 : over(Part::MountNo) ? 1 : -1;
    m.askYes = t.yes;
    m.askNo = t.no;

    m.picking = sh.picking >= 0 && sh.picking < ew::kSlots;
    m.pickTitle = m.picking ? t.labels[sh.picking] : std::string();
    m.pickNone = t.pickNone;
    const int count = m.picking ? int(d.picks.size()) : 0, first = ew::firstPick(count, sh.pickFocus);
    m.pickCount = count > ew::kPicks ? std::to_string(sh.pickFocus + 1) + " / " + std::to_string(count) : "";
    m.picks.clear();
    for (int i = first; i < std::min(count, first + ew::kPicks); ++i) {
        PickV v;
        v.index = i;
        v.name = named(d.picks[size_t(i)]);
        v.hot = over(Part::Pick, i);
        v.focus = i == sh.pickFocus;
        pictured(v, d.picks[size_t(i)].icon);
        m.picks.push_back(v);
    }

    m.setsTitle = t.setsTitle;
    m.setsNote = d.setsNote.empty() ? t.setsHint : d.setsNote;
    m.putWord = t.setPut;
    m.wornWord = t.setWorn;
    m.keepWord = t.setKeep;
    m.clearWord = t.setClear;
    m.setRows.clear();
    const float side = std::round(22 * scale);
    for (int i = 0; i < ew::kSetRows; ++i) {
        const ew::SetRow& r = d.sets[i];
        SetRowV v;
        v.number = std::to_string(i + 1);
        v.things = r.kept ? r.things : t.setEmpty;
        v.saved = r.kept, v.on = r.worn;
        v.focus = sh.pad && sh.focus == ew::kSlots + i;
        v.hot = over(Part::SetPut, i) ? 0 : over(Part::SetKeep, i) ? 1 : over(Part::SetClear, i) ? 2 : -1;
        for (const panel::Picture* icon : r.icons) v.icons.push_back({from.icon(icon), side, side});
        m.setRows.push_back(v);
    }

    m.cards = t.cards;
    m.drag = t.drag;
    m.pad = sh.pad;
    m.padItems.clear();
    if (!sh.pad) return;
    for (const ew::PadHint& hint : ew::padHints(d, sh, t)) {
        PadV v;
        v.h = std::round(17 * scale);
        v.glyph = from.badge(int(hint.button), v.h, v.w);
        v.words = *hint.words;
        m.padItems.push_back(v);
    }
}

bool refit(Rml::ElementDocument* doc, ew::Layout& L) {
    if (!doc || !doc->IsVisible()) return false;
    const Places at(doc);  // 3.0.28-beta.34: one walk for them all
    const std::vector<Placed> slots = at.of("slot");
    const Rml::Vector2f size = doc->GetBox().GetSize(Rml::BoxArea::Border);
    if (slots.size() != size_t(ew::kSlots) || size.x <= 0 || size.y <= 0) return false;
    const auto one = [&at](const char* part) {
        const std::vector<Placed> p = at.of(part);
        return p.empty() ? panel::Box{} : p.front().box;
    };
    L.w = int(std::ceil(size.x)), L.h = int(std::ceil(size.y));
    L.glass = {0, 0, size.x, size.y};
    const panel::Box head = one("title");
    L.title = {0, 0, size.x, head.y + head.h};
    L.close = one("close");
    for (const Placed& p : slots)
        if (p.index >= 0 && p.index < ew::kSlots) L.slots[size_t(p.index)] = p.box;
    L.pickList = one("picklist");
    L.picks.clear();
    const std::vector<Placed> picks = at.of("pick");
    for (const Placed& p : picks) L.picks.push_back(p.box);
    L.firstPick = picks.empty() ? 0 : picks.front().index;
    L.buttons.clear();
    static constexpr struct {
        const char* name;
        Part part;
    } kButtons[] = {{"mountyes", Part::MountYes},   {"mountno", Part::MountNo}, {"mountoff", Part::Mount},
                    {"turnleft", Part::TurnLeft},   {"turnright", Part::TurnRight}, {"setput", Part::SetPut},
                    {"setkeep", Part::SetKeep},     {"setclear", Part::SetClear}};
    for (const auto& b : kButtons)  // the question first: it stands over the sign
        for (const Placed& p : at.of(b.name)) L.buttons.push_back({b.part, p.index, p.box});
    return true;
}

}  // namespace uagfx::uikit::equip
