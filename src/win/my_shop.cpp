#include "win/my_shop.hpp"

#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "core/char_block.hpp"
#include "core/item_window.hpp"
#include "core/my_shop.hpp"
#include "core/settings/strings.hpp"
#include "core/ui_chime.hpp"
#include "win/client_tables.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/game_item.hpp"
#include "win/game_memory.hpp"
#include "win/game_wnd.hpp"
#include "win/info_card.hpp"
#include "win/live_card.hpp"
#include "win/log.hpp"
#include "win/sound_hook.hpp"
#include "win/words.hpp"

namespace uagfx::win::myshopwin {
namespace {

// 3.0.24-beta.23: the server's vending_tax (conf/battle items.conf); 3.0.24-beta.32: taken since its fix of 27.11
// (2 %) - the payments seen count, this only for a sale whose payment was not seen
constexpr int kVendingTax = 200;
constexpr uint16_t kZenyType = 20;  // 0x00b1's SP_ZENY
bool g_chime = true;              // 3.0.24-beta.23: [interface] sale_chime
// the sale's soft chime (core/ui_chime), made once: the game's player reads it while it plays
const std::vector<uint8_t>& saleChime() {
    static const std::vector<uint8_t> wav = chime::wav(chime::Kind::Sale);
    return wav;
}

namespace ms = uagfx::myshop;
using settings::Text;

constexpr gamewnd::Known kShop{gamewnd::kManager + 0x150, 0x69B478, 0x4B0A60};
constexpr const char* kShopWindow = "my shop: the game's own-shop window";
constexpr uint32_t kForSale = 0x771148 + 0xF7C;  // the session's list of the things for sale
constexpr uint32_t kSign = 0x772D98;             // the shop's sign the game keeps (a char*)

// 3.0.18-beta.90 (live windows, group 3): one's own open shop a live window - what is left by flexbox, its worth,
// «Закрити лавку». 3.0.18-beta.143 (the windows' audit): each thing's sold count, what is inside it, its card by a
// right click; «Зароблено» and the sales as the server tells them (0x0137, the newest first)
const char* kLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw vsw" data-style-background-color="ground">
<div class="head"><span class="title">{{title}}</span></div>
<span class="x ctl" data-event-click="ms_close()"><span class="cxa"></span><span class="cxb"></span></span>
<div class="list"><div class="ware ctl" data-for="r, i : rows" data-event-mousedown="ms_card(i)"><img
  data-if="r.icon != ''" data-attr-src="r.icon"/>
<div class="wname"><span class="name" data-style-color="r.colour">{{r.name}}</span><span class="inside"
  data-if="r.inside != ''">{{r.inside}}</span><span class="stock">{{r.left}}<span class="sold"
  data-if="r.sold != ''"> &#xB7; {{r.sold}}</span></span></div>
<span class="price">{{r.price}}</span></div>
<div class="hint" data-if="rows.size == 0">{{empty}}</div></div>
<div class="sums"><div class="srow"><span class="lbl">{{worth_word}}</span><span
  class="val">{{worth}}</span></div><div class="srow"><span class="lbl">{{earned_word}}</span><span
  class="val good">{{earned}}</span></div><div class="srow" data-if="buyer != ''"><span
  class="lbl">{{buyer_word}}</span><span class="val">{{buyer}}</span></div></div>
<div class="lbl">{{sales_word}}</div>
<div class="sales"><div class="sale" data-for="x : sales"><span class="t">{{x.time}}</span><span
  class="what">{{x.what}}</span><span class="z">{{x.zeny}}</span></div>
<div class="hint" data-if="sales.size == 0">{{no_sales}}</div></div>
<div class="hint">{{tip}}</div>
<div class="btns"><div class="btn main ctl" data-event-click="ms_close()">{{close}}</div></div>
<div id="ring" class="ring"></div>
</body></rml>)RML";
struct OwnWareView {
    Rml::String name, left, price, icon, inside, sold, colour = "#eef2f8";
    bool operator==(const OwnWareView& o) const {
        return name == o.name && left == o.left && price == o.price && icon == o.icon && inside == o.inside &&
               sold == o.sold && colour == o.colour;
    }
};
struct SaleView {  // 3.0.18-beta.143
    Rml::String time, what, zeny;
    bool operator==(const SaleView& o) const { return time == o.time && what == o.what && zeny == o.zeny; }
};

struct State : LiveCard {
    State() : LiveCard(winstack::Win::MyShop) {}
    gamewnd::Hidden game;
    std::vector<OwnWareView> wares;
    std::vector<SaleView> sales;  // 3.0.18-beta.143
    Rml::String title, worthWord, worth, close, empty, earnedWord, earned, salesWord, noSales, tip;
    Rml::String buyerWord, buyer;  // 3.0.24-beta.23: the last buyer as the server names them ("" none yet)
    uaui::Pictures icons;
    ms::Ledger ledger;
    bool opened = false;    // the shop seen open (its sales kept till it closes)
    std::string lastBuyer;  // 3.0.24-beta.23: the server's «%s has bought your item(s).» - its name
    bool chimeDue = false;  // 3.0.24-beta.23: a sale's chime, played on the next frame (the game's sound player)
    unsigned codePage = 0;
    std::vector<ms::Row> rows;
    std::string sign;
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

void readShop(State& s) {
    s.rows.clear();
    for (const gameitem::Thing& t : gameitem::list(kForSale)) {
        if (!t.id) continue;
        ms::Row r;
        r.name = gameitem::name(t, s.codePage, &r.inside);
        r.colour = infocardwin::nameHex(t.id, t.raw, uitheme::Group::Trade);
        r.icon = clienttables::itemIcon(t.id, itemwin::iconSide(s.scale) * 7 / 8, 4 * s.scale);
        r.left = t.count, r.price = t.price, r.refine = t.refine;
        r.index = t.index, r.info = t.at;  // 3.0.18-beta.143
        s.ledger.stock(r.index, r.refine > 0 ? "+" + std::to_string(r.refine) + " " + r.name : r.name, r.price);
        s.rows.push_back(std::move(r));
    }
    const uint32_t sign = read32(kSign);
    char buf[81] = {};
    s.sign = sign && readGame(sign, buf, 80) ? utf8Of(widened(buf, s.codePage)) : "";
}

void closeShop(State& s) {
    const uint32_t window = kShop.now();
    if (!window) return;
    if (s.told++ < 30) LOG_INFO("my shop: «Закрити лавку» - the window's 0x87 (the game closes the shop)");
    gamewnd::press(window, ms::kCloseButton);
}

// What the markup shows of it
void fill(State& s) {
    const auto money = [](long long z) { return charblock::grouped(z) + " z"; };
    std::vector<OwnWareView> wares;
    for (const ms::Row& r : s.rows) {
        OwnWareView v;
        v.name = r.refine > 0 ? "+" + std::to_string(r.refine) + " " + r.name : r.name;
        v.left = settings::fmt(say(Text::MyShopLeft), {std::to_string(r.left)});
        v.price = money(r.price);
        v.inside = r.inside;
        v.colour = r.colour;
        v.icon = s.icons.of(r.icon);
        const int sold = s.ledger.soldOf(r.index);  // 3.0.24-beta.23 (the spec): «продано N з M»
        if (sold > 0)
            v.sold = settings::fmt(say(Text::MyShopSoldOf), {std::to_string(sold), std::to_string(sold + r.left)});
        wares.push_back(std::move(v));
    }
    uikit::put(s.live.doc, "rows", s.wares, std::move(wares));
    std::vector<SaleView> sales;  // 3.0.18-beta.143: the newest first (8 shown)
    for (const ms::Sale& x : s.ledger.sales()) {
        if (sales.size() >= 8) break;
        sales.push_back(SaleView{x.time, std::to_string(x.amount) + " \xC3\x97 " + x.name, "+" + money(x.zeny)});
    }
    uikit::put(s.live.doc, "sales", s.sales, std::move(sales));
    // «Зароблено»: 3.0.24-beta.32 (the server's tax taken since its fix of 27.11): what the server paid (ms::Ledger)
    uikit::Values(s.live.doc)(s.title, s.sign.empty() ? say(Text::MyShopTitle)
                                                      : settings::fmt(say(Text::MyShopSign), {s.sign}))(
        s.worthWord, say(Text::MyShopWorth))(s.worth, money(ms::worth(s.rows)))(s.close, say(Text::MyShopClose))(
        s.empty, say(Text::MyShopSold))(s.earnedWord, say(Text::MyShopEarned))(
        s.earned, money(s.ledger.paid(kVendingTax)))(s.salesWord, say(Text::MyShopSales))(
        s.noSales, say(Text::MyShopNoSales))(s.tip, say(Text::ThingCardTip))(s.buyerWord, say(Text::MyShopBuyer))(
        s.buyer, s.lastBuyer);
}

// 3.0.27-beta.86 (F212): its things, else its sales - by a row (the dead sheet's scroll was moved, unseen)
void scrollLists(State& s, bool down) {
    if (!s.live.shown) return;
    for (const char* list : {".list", ".sales"})
        for (Rml::Element* box : uikit::shownOf(*s.live.doc.doc(), list))
            if (uikit::scrollBy(*box, (down ? 38 : -38) * uaui::dp() * s.live.doc.zoomed())) return;
}

}  // namespace

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.codePage = codePage;
    s.turn(on, "my shop: [interface] my_shop");
    s.make("my shop", kLive, [&s](Rml::DataModelConstructor& m) {
        uikit::rows<OwnWareView>(m, "name", &OwnWareView::name, "left", &OwnWareView::left, "price",
                                 &OwnWareView::price, "icon", &OwnWareView::icon, "inside", &OwnWareView::inside,
                                 "sold", &OwnWareView::sold, "colour", &OwnWareView::colour);
        uikit::rows<SaleView>(m, "time", &SaleView::time, "what", &SaleView::what, "zeny", &SaleView::zeny);
        m.Bind("rows", &s.wares);
        m.Bind("sales", &s.sales);
        m.Bind("title", &s.title);
        m.Bind("worth_word", &s.worthWord);
        m.Bind("worth", &s.worth);
        m.Bind("earned_word", &s.earnedWord);
        m.Bind("earned", &s.earned);
        m.Bind("buyer_word", &s.buyerWord);  // 3.0.24-beta.23
        m.Bind("buyer", &s.buyer);
        m.Bind("sales_word", &s.salesWord);
        m.Bind("no_sales", &s.noSales);
        m.Bind("tip", &s.tip);
        m.Bind("close", &s.close);
        m.Bind("empty", &s.empty);
        uikit::on(m, "ms_card", [&s](Rml::Event& e, int at) {  // 3.0.18-beta.143: a right click - the thing's card
            if (e.GetParameter<int>("button", 0) == 1 && at >= 0 && size_t(at) < s.rows.size())
                infocardwin::showItem(s.rows[size_t(at)].info);
        });
        uikit::on(m, "ms_close", [&s] { closeShop(s); });
    });
    const bool world = inGameWorld();
    const uint32_t window = world ? kShop.now() : 0;
    if (world) s.game.hold(window, on, kShopWindow);
    if (window && !s.opened) {  // 3.0.18-beta.143: the shop opened - its sales from none
        s.opened = true;
        s.ledger.clear();
        s.lastBuyer.clear();  // 3.0.24-beta.23
    } else if (!window && world) {
        s.opened = false;
    }
    if (std::exchange(s.chimeDue, false) && g_chime)  // 3.0.24-beta.23 (the spec: «тихий звук при продаже»)
        playOwn(saleChime().data());
    if (!s.open(on && window, game, k, targetWidth, targetHeight)) return;
    if (s.fresh) LOG_INFO("my shop: the game's own-shop window - the new card shows it");
    readShop(s);
    fill(s);
    s.put([&s](int w, int h) {
        return cardplace::inside(int(float(s.targetW) * 0.64f), int(float(s.targetH) * 0.20f), w, h, s.targetW,
                                 s.targetH);
    }, ".btn, .x");
}

bool shown() { return state().shown; }

bool open() { return kShop.now() != 0; }

void beforeGameDraw() {
    State& s = state();
    if (s.on && inGameWorld()) s.game.hold(kShop.now(), true, kShopWindow);
}

void padCommand(PadCommand c) {
    State& s = state();
    if (!s.shown) return;
    switch (c) {
        case PadCommand::Up:
        case PadCommand::Down: scrollLists(s, c == PadCommand::Down); break;
        case PadCommand::Close: closeShop(s); break;
    }
}

void setChime(bool on) { g_chime = on; }

void packet(const packets::Event& e) {  // 3.0.18-beta.143: a sale from the shop - its line in «Продажі»
    // 3.0.24-beta.23 (the spec's «Моя лавка»: «последний покупатель»): the server's line to the merchant names the
    // buyer (uAthena msg 265, buyer_name yes; clif_disp_onlyself - the guild chat's packet 0x017f)
    if (const auto* g = std::get_if<packets::GuildChat>(&e)) {
        const std::string who = ms::buyerOf(g->text);
        if (!who.empty() && state().opened) state().lastBuyer = utf8Of(widened(who, state().codePage));
        return;
    }
    // 3.0.24-beta.32: the character's zeny (0x00b1, type 20) - a sale's payment comes right before its 0x0137
    if (const auto* z = std::get_if<packets::StatusLong>(&e)) {
        if (z->type == kZenyType) state().ledger.zeny(z->value, GetTickCount64());
        return;
    }
    const auto* x = std::get_if<packets::ShopSold>(&e);
    if (!x) return;
    State& s = state();
    s.chimeDue = true;  // 3.0.24-beta.23: its chime on the next frame
    SYSTEMTIME t{};
    GetLocalTime(&t);
    char hm[8];
    std::snprintf(hm, sizeof hm, "%02u:%02u", unsigned(t.wHour), unsigned(t.wMinute));
    ms::Sale sale;
    if (s.ledger.sold(x->index, x->amount, hm, sale, GetTickCount64()))
        LOG_INFO("my shop: sold %d x %s for %lld z (%lld z in all; the server paid %lld z of it)", sale.amount,
                 sale.name.c_str(), sale.zeny, s.ledger.earned(), s.ledger.paid(kVendingTax));
    else
        LOG_INFO("my shop: a sale of place %d (%d) not matched to a thing", x->index, x->amount);
}

LiveCard& card() { return state(); }

}  // namespace uagfx::win::myshopwin
