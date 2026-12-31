#include "uikit/shop_live.hpp"

#include <RmlUi/Core.h>

#include <algorithm>
#include <cmath>

#include "core/char_block.hpp"
#include "core/settings/strings.hpp"
#include "uikit/hits.hpp"

namespace uagfx::uikit::shop {
namespace {

namespace sw = uagfx::shopwin;
using charblock::grouped;
using padglyph::Button;
using sw::Part;

const char* kRml = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw shl" data-style-font-size="base + 'px'" data-style-background-color="ground">
<div class="head" data-hit="title"><span class="title">{{title}}</span><span class="pl">{{place}}</span></div>
<div class="x" data-hit="close" data-class-hot="over == 'close'"><span class="cxa"></span><span
  class="cxb"></span></div>
<div class="tabs"><img class="tg" data-if="pad" data-attr-src="back.glyph" data-style-width="back.w + 'px'"
  data-style-height="back.h + 'px'"/><div class="tab" data-for="t, i : tabs" data-hit="tab" data-attr-data-index="i"
  data-class-on="t.on" data-class-hot="t.hot">{{t.name}}</div><img class="tg" data-if="pad"
  data-attr-src="onward.glyph" data-style-width="onward.w + 'px'" data-style-height="onward.h + 'px'"/></div>
<div class="cols"><div class="lcol">
<div class="search" data-hit="search" data-class-typing="typing"><img data-if="searchIcon != ''"
  data-attr-src="searchIcon"/><ua-field class="q" data-attr-anchor="chosen">{{query}}<span class="caret"
  data-if="typing" data-class-off="!caret"></span><span class="qh" data-if="hint != ''">{{hint}}</span></ua-field></div>
<div class="lh"><span class="hw">{{wareWord}}</span><span class="hp2">{{priceWord}}</span><span
  class="hwt">{{weightWord}}</span></div>
<div class="wlist" data-hit="list" data-style-height="listH + 'rem'"><div class="none"
  data-if="listWords != ''">{{listWords}}</div><div class="wr" data-for="w : wares" data-hit="ware"
  data-attr-data-index="w.ware" data-class-hot="w.hot"><div class="fr" data-if="w.framed"></div><div class="inc"
  data-if="w.mark != ''"></div><div class="ic"><img data-if="w.icon != ''" data-attr-src="w.icon"
  data-style-width="side + 'px'" data-style-height="side + 'px'"/></div><div class="nm"
  data-class-unknown="w.unknown"><span class="wn">{{w.name}}</span><span class="cnt"
  data-if="w.count != ''">{{w.count}}</span></div><span class="mk" data-if="w.mark != ''">{{w.mark}}</span><span
  class="pr">{{w.price}}</span><span class="wt">{{w.weight}}</span></div><div class="bar" data-if="listBar.size > 0"
  data-hit="listbar" data-class-hot="over == 'listbar'"><div class="tr"></div><div class="th"
  data-style-top="listBar.at + '%'" data-style-height="listBar.size + '%'"></div></div></div></div>
<div class="rcol"><div class="ct">{{cartWord}}</div>
<div class="ch"><span class="hw">{{wareWord}}</span><span class="ha"
  data-if="lines.size > 0">{{amountWord}}</span><span class="hs" data-if="lines.size > 0">{{sumWord}}</span></div>
<div class="cart" data-hit="cart"><div class="none" data-if="cartWords != ''">{{cartWords}}</div><div class="line"
  data-for="l : lines" data-hit="line" data-attr-data-index="l.ware" data-class-hot="l.hot"><div class="fr"
  data-if="l.framed"></div><div class="ic"><img data-if="l.icon != ''" data-attr-src="l.icon"
  data-style-width="side + 'px'" data-style-height="side + 'px'"/></div><span class="ln">{{l.name}}</span><span
  class="st" data-hit="less" data-attr-data-index="l.ware" data-class-hot="l.over == 'less'">&#x2212;</span><div
  class="am" data-hit="amount" data-attr-data-index="l.ware" data-class-typed="l.typed"
  data-class-hot="l.over == 'amount'"><span>{{l.amount}}</span><span class="caret"
  data-if="l.caret"></span></div><span class="st" data-hit="more" data-attr-data-index="l.ware"
  data-class-hot="l.over == 'more'">+</span><span class="sm">{{l.sum}}</span><span class="dr" data-hit="drop"
  data-attr-data-index="l.ware" data-class-hot="l.over == 'drop'">&#x00D7;</span></div><div class="bar"
  data-if="cartBar.size > 0" data-hit="cartbar" data-class-hot="over == 'cartbar'"><div class="tr"></div><div
  class="th" data-style-top="cartBar.at + '%'" data-style-height="cartBar.size + '%'"></div></div></div>
<div class="tots"><div class="tot" data-for="r : totals"><span class="tl">{{r.label}}</span><span class="tv"
  data-class-amber="r.warns" data-class-red="r.stops">{{r.value}}</span></div></div>
<div class="acts"><div class="go" data-hit="confirm" data-class-ok="ok" data-class-hot="over == 'confirm'"><span
  class="gw">{{confirm}}</span><img data-if="pad" data-attr-src="start.glyph" data-style-width="start.w + 'px'"
  data-style-height="start.h + 'px'"/><span class="cap" data-if="!pad">Enter</span></div><div class="clr"
  data-hit="clear" data-class-on="clearOn" data-class-hot="over == 'clear'">{{clear}}</div><div class="clr on"
  data-hit="etc" data-if="etc != ''" data-class-hot="over == 'etc'">{{etc}}</div></div>
<div class="note" data-class-told="told">{{note}}</div></div></div>
<div class="foot" data-class-pad="pad"><div class="key" data-for="k : keys"><span class="cap">{{k.cap}}</span><span
  class="kw">{{k.words}}</span></div><div class="key" data-for="b : buttons"><img data-attr-src="b.glyph"
  data-style-width="b.w + 'px'" data-style-height="b.h + 'px'"/><span class="kw">{{b.words}}</span></div></div>
</body></rml>)RML";

// Its parts as the markup calls them, the upper ones first: a press falls on the first that is there
struct Named {
    Part part;
    const char* word;
};
constexpr Named kParts[] = {
    {Part::Close, "close"},     {Part::Tab, "tab"},         {Part::Search, "search"}, {Part::Confirm, "confirm"},
    {Part::Clear, "clear"},     {Part::Etc, "etc"},         {Part::Less, "less"},     {Part::Amount, "amount"},
    {Part::More, "more"},       {Part::TakeBack, "drop"},   {Part::Line, "line"},     {Part::Ware, "ware"},
    {Part::ListBar, "listbar"}, {Part::CartBar, "cartbar"}, {Part::List, "list"},     {Part::Cart, "cart"},
    {Part::Title, "title"}};

const char* wordOf(Part part) {
    for (const Named& n : kParts)
        if (n.part == part) return n.word;
    return "";
}

std::string nameOf(const sw::Ware& w) { return w.refine > 0 ? "+" + std::to_string(w.refine) + " " + w.name : w.name; }

}  // namespace

const char* rml() { return kRml; }

void bind(Rml::DataModelConstructor& c, Model& m) {
    bits(c);
    rows<TabV>(c, "name", &TabV::name, "on", &TabV::on, "hot", &TabV::hot);
    rows<WareV>(c, "ware", &WareV::ware, "icon", &WareV::icon, "name", &WareV::name, "count", &WareV::count, "mark",
                &WareV::mark, "price", &WareV::price, "weight", &WareV::weight, "hot", &WareV::hot, "framed",
                &WareV::framed, "unknown", &WareV::unknown);
    rows<LineV>(c, "ware", &LineV::ware, "icon", &LineV::icon, "name", &LineV::name, "amount", &LineV::amount, "sum",
                &LineV::sum, "over", &LineV::over, "hot", &LineV::hot, "framed", &LineV::framed, "typed",
                &LineV::typed, "caret", &LineV::caret);
    rows<TotalV>(c, "label", &TotalV::label, "value", &TotalV::value, "warns", &TotalV::warns, "stops",
                 &TotalV::stops);
    rows<KeyV>(c, "cap", &KeyV::cap, "words", &KeyV::words);
    c.Bind("base", &m.base);
    c.Bind("side", &m.side);
    c.Bind("listH", &m.listH);
    c.Bind("ground", &m.ground);
    c.Bind("title", &m.title);
    c.Bind("place", &m.place);
    c.Bind("query", &m.query);
    c.Bind("hint", &m.hint);
    c.Bind("searchIcon", &m.searchIcon);
    c.Bind("wareWord", &m.wareWord);
    c.Bind("priceWord", &m.priceWord);
    c.Bind("weightWord", &m.weightWord);
    c.Bind("cartWord", &m.cartWord);
    c.Bind("amountWord", &m.amountWord);
    c.Bind("sumWord", &m.sumWord);
    c.Bind("listWords", &m.listWords);
    c.Bind("cartWords", &m.cartWords);
    c.Bind("confirm", &m.confirm);
    c.Bind("clear", &m.clear);
    c.Bind("etc", &m.etc);
    c.Bind("note", &m.note);
    c.Bind("over", &m.over);
    c.Bind("chosen", &m.chosen);
    c.Bind("pad", &m.pad);
    c.Bind("typing", &m.typing);
    c.Bind("caret", &m.caret);
    c.Bind("ok", &m.ok);
    c.Bind("clearOn", &m.clearOn);
    c.Bind("told", &m.told);
    c.Bind("back", &m.back);
    c.Bind("onward", &m.onward);
    c.Bind("start", &m.start);
    c.Bind("tabs", &m.tabs);
    c.Bind("wares", &m.wares);
    c.Bind("lines", &m.lines);
    c.Bind("listBar", &m.listBar);
    c.Bind("cartBar", &m.cartBar);
    c.Bind("totals", &m.totals);
    c.Bind("keys", &m.keys);
    c.Bind("buttons", &m.buttons);
}

void fill(Model& m, const sw::Data& d, const sw::Show& sh, const sw::Texts& t, float scale, const Sources& from) {
    const bool buy = d.tab == sw::Tab::Buy, framed = sh.framed || sh.pad;
    const auto press = [&](Button which, const std::string& words) { return button(from, which, words, scale); };
    m.base = 12 * scale;
    m.side = float(sw::iconSide(scale));
    m.title = d.name.empty() ? t.title : d.name, m.place = d.place;
    m.over = wordOf(sh.over.part);
    m.pad = sh.pad;
    m.back = m.onward = m.start = {};
    if (sh.pad) m.back = press(Button::LB, {}), m.onward = press(Button::RB, {}), m.start = press(Button::Start, {});
    m.tabs.clear();
    for (const bool sell : {false, true})
        m.tabs.push_back({sell ? t.sell : t.buy, sell != buy, sh.over == sw::Hit{Part::Tab, int(sell)}});

    const std::string& query = sh.search.text;
    m.typing = sh.typing, m.caret = sh.caretOn;
    m.query = query, m.hint = query.empty() && !sh.typing ? t.search : "";
    m.chosen = sh.typing && sh.search.all ? 0 : -1;
    m.wareWord = t.ware, m.priceWord = t.price, m.weightWord = t.weight;
    const std::vector<int> shown = sw::shownOf(d.wares, query);
    m.listWords = d.waiting        ? t.waiting
                  : !shown.empty() ? std::string()
                  : !query.empty() ? settings::fmt(t.notFound, {query})
                  : buy            ? std::string()
                                   : t.nothingToSell;
    m.listH = float(sh.rows) * sw::rowStep(1) / 12;
    m.listBar = bar(sw::thumbOf(d, sh, false));
    m.wares.clear();
    for (int i = sh.scroll; i < std::min(sh.scroll + sh.rows, int(shown.size())); ++i) {
        const int ware = shown[size_t(i)], taken = sw::amountOf(d.cart, ware);
        const sw::Ware& w = d.wares[size_t(ware)];
        WareV v;
        v.ware = ware;
        v.icon = from.icon(w.icon);
        v.name = nameOf(w);
        if (w.count > 1) v.count = "\xC3\x97" + std::to_string(w.count);
        if (taken > 0) v.mark = "\xE2\x86\x92 " + grouped(taken);
        v.price = sw::money(w.price);
        if (w.weight >= 0) v.weight = sw::weightText(w.weight);
        v.hot = sh.over == sw::Hit{Part::Ware, ware};
        v.framed = framed && !sh.cartFocus && i == sh.ware;
        v.unknown = !w.identified;
        m.wares.push_back(std::move(v));
    }

    m.cartWord = t.cart, m.amountWord = t.amount, m.sumWord = t.sum;
    m.cartWords = d.cart.empty() ? t.empty : "";
    m.cartBar = bar(sw::thumbOf(d, sh, true));
    m.lines.clear();
    for (int i = sh.cartScroll; i < std::min(sh.cartScroll + sw::kCartRows, int(d.cart.size())); ++i) {
        const sw::Line& line = d.cart[size_t(i)];
        if (line.ware < 0 || line.ware >= int(d.wares.size())) continue;
        const sw::Ware& w = d.wares[size_t(line.ware)];
        LineV v;
        v.ware = line.ware;
        v.icon = from.icon(w.icon);
        v.name = nameOf(w);
        v.typed = sh.edit.ware == line.ware, v.caret = v.typed && sh.caretOn;
        v.amount = v.typed ? sh.edit.digits : grouped(line.amount);
        v.sum = sw::money((long long)w.price * line.amount);
        if (sw::ofCart(sh.over.part) && sh.over.index == line.ware) v.hot = true, v.over = wordOf(sh.over.part);
        v.framed = framed && sh.cartFocus && i == sh.line;
        m.lines.push_back(std::move(v));
    }

    const sw::Sums sum = sw::sums(d);
    std::string weight = grouped(sum.weightAfter);
    if (d.weightMost > 0)
        weight += " / " + grouped(d.weightMost) + " \xC2\xB7 " + std::to_string(sum.weightPercent) + " %";
    const bool heavy = sum.weightPercent >= 90;
    m.totals = {{t.total, sw::money(sum.total)},
                {buy ? t.left : t.after, sw::money(sum.zenyAfter), false, sum.zenyAfter < 0},
                {buy ? t.weightBuy : t.weightSell, weight, !heavy && sum.weightPercent >= 50, heavy}};
    m.ok = sum.ok;
    m.confirm = buy ? t.buy : t.sell;
    m.clear = t.clear, m.clearOn = !d.cart.empty();
    m.etc = buy ? "" : t.etc;
    const bool typed = sh.edit.ware >= 0;
    m.told = typed || !sh.said.empty();
    m.note = typed              ? settings::fmt(t.editHint, {grouped(sw::mostFor(d, sh.edit.ware))})
             : !sh.said.empty() ? sh.said
                                : t.note;

    m.keys.clear(), m.buttons.clear();
    if (sh.pad)
        m.buttons = {press(Button::A, t.plus), press(Button::X, t.minus), press(Button::LT, t.remove),
                     press(Button::Y, t.info), press(Button::B, t.close)};
    else
        for (const sw::FooterKey& k : sw::footerKeys(t, d.tab)) m.keys.push_back({k.cap, k.words});
}

bool refit(Rml::ElementDocument* doc, sw::Layout& L) {
    if (!doc || !doc->IsVisible()) return false;
    const Rml::Vector2f size = doc->GetBox().GetSize(Rml::BoxArea::Border);
    if (size.x <= 0 || size.y <= 0) return false;
    L.w = int(std::ceil(size.x)), L.h = int(std::ceil(size.y));
    L.glass = {0, 0, size.x, size.y};
    L.spots.clear();
    const Places at(doc);  // one walk for them all
    for (const Named& n : kParts)
        for (const Placed& p : at.of(n.word)) L.spots.push_back({{n.part, p.index}, p.box});
    return true;
}

}  // namespace uagfx::uikit::shop
