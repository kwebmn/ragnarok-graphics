#include "win/vend_setup.hpp"

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "core/item_window.hpp"
#include "core/layout.hpp"
#include "core/settings/strings.hpp"
#include "core/vend_prices.hpp"
#include "core/vend_setup.hpp"
#include "pad/core/config/bindings.hpp"
#include "pad/win/runtime.hpp"
#include "win/client_tables.hpp"
#include "win/game_camera.hpp"
#include "win/game_edit.hpp"
#include "win/game_item.hpp"
#include "win/game_memory.hpp"
#include "win/game_mode.hpp"
#include "win/game_wnd.hpp"
#include "win/info_card.hpp"
#include "win/item_net.hpp"
#include "win/live_card.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/stash_watch.hpp"
#include "win/words.hpp"

namespace uagfx::win::vendsetupwin {
namespace {

namespace vs = uagfx::vendsetup;
namespace iw = uagfx::itemwin;
using settings::Text;

// uaRO.exe's: the shop being made (its sign's edit, a price's edit a thing for sale, its places) and the cart's things
// one may put up; the session's lists of both; the kind of the thing the game's mode drags
constexpr gamewnd::Known kShop{gamewnd::kManager + 0x148, 0x69BA68, 0x4BFE40};
constexpr gamewnd::Known kStock{gamewnd::kManager + 0x144, 0x69B808, 0x4B8760};
constexpr uint32_t kSignEdit = 0x70, kPriceEdits = 0x7C, kPlaces = 0xB0;
constexpr uint32_t kSession = 0x771148, kCartList = kSession + 0xF70, kSaleList = kSession + 0xF94;
constexpr uint32_t kDragInfo = 0x32C;
constexpr int kOk = 0x76, kCancel = 0x77, kDropMsg = 0x26;
constexpr int kCartDrag = 0x5D, kSaleDrag = 0x5E, kEndDrag = 0x13, kCartKind = 0xB, kSaleKind = 10;
constexpr int kMostPlaces = 13;  // the price edits the window has (FUN_004bfe40's drop: 0 .. 0xC)

// 3.0.18-beta.90 (live windows, group 3): setting up one's shop a live window - the cart and the sale side by side
// by flexbox, the sign's and prices' fields the game's
const char* kLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw vstw" data-style-background-color="ground">
<div class="head"><span class="title">{{title}}</span></div>
<span class="x ctl" data-event-click="vt_cancel()"><span class="cxa"></span><span class="cxb"></span></span>
<div class="lbl">{{sign_word}}</div>
<ua-field class="field ctl" data-class-typing="focus == 0" data-attr-caret="caret_at" data-attr-anchor="caret_from"
  data-event-click="vt_sign()">{{sign}}<span class="caret" data-if="focus == 0"
  data-class-off="!caret"></span></ua-field>
<div class="cols"><div class="col"><div class="lbl">{{cart_word}}</div><div class="list" id="cart">
<div class="ware ctl" data-for="r, i : cart" data-event-click="vt_cart(i)"
  data-event-mousedown="vt_card(0, i)"><img data-if="r.icon != ''"
  data-attr-src="r.icon"/><div class="wname"><span class="name" data-style-color="r.colour">{{r.name}}</span><span
  class="inside"
  data-if="r.inside != ''">{{r.inside}}</span><span
  class="stock">{{r.count}}</span><span class="mkt" data-if="r.market != ''">{{r.market}}</span></div></div>
<div class="hint" data-if="cart.size == 0">{{empty}}</div></div></div>
<div class="col"><div class="lbl">{{sale_word}}</div><div class="list" id="sale">
<div class="ware ctl" data-for="r, i : sale" data-event-mousedown="vt_card(1, i)"><img data-if="r.icon != ''"
  data-attr-src="r.icon"/><div class="wname"><span class="name" data-style-color="r.colour">{{r.name}}</span><span
  class="inside"
  data-if="r.inside != ''">{{r.inside}}</span><span class="stock">{{r.count}}</span><span class="mkt"
  data-if="r.market != ''">{{r.market}}</span></div><ua-field class="field price ctl"
  data-class-typing="focus == i + 1" data-attr-caret="caret_at" data-attr-anchor="caret_from"
  data-event-click="vt_price(i)">{{r.price}}<span class="caret"
  data-if="focus == i + 1" data-class-off="!caret"></span></ua-field><span class="pm ctl xk"
  data-event-click="vt_remove(i)"><span class="cxa"></span><span class="cxb"></span></span></div>
</div><div class="hint">{{price_hint}}</div><div class="all" data-if="all != ''">{{all}}</div></div></div>
<div class="hint" data-if="hint != ''">{{hint}}</div>
<div class="btns"><div class="btn ctl" data-event-click="vt_cancel()">{{cancel}}</div>
<div class="btn main ctl" data-event-click="vt_open()">{{open}}</div></div>
<div id="ring" class="ring"></div>
</body></rml>)RML";
struct WareView {
    Rml::String name, count, price, icon;
    Rml::String market;              // 3.0.18-beta.104: the site's market line ("" none)
    Rml::String inside;              // 3.0.18-beta.142: its cards and free slots
    Rml::String colour = "#eef2f8";  // 3.0.18-beta.144: its name's
    bool operator==(const WareView& o) const {
        return name == o.name && count == o.count && price == o.price && icon == o.icon && market == o.market &&
               inside == o.inside && colour == o.colour;
    }
};

// One of the two lists: the cart's things or those for sale
struct Side {
    std::vector<vs::Row> rows;
    std::vector<uint32_t> infos;  // 3.0.18-beta.142: each one's ITEM_INFO in the game (its card)
    std::vector<WareView> views;
};

struct State : LiveCard {
    State() : LiveCard(winstack::Win::VendSetup) {}
    gamewnd::Hidden shop, stock;  // the game's two
    Side cart, sale;
    uaui::Pictures icons;
    Rml::String title, signWord, sign, cartWord, saleWord, openWord, cancelWord, empty, priceHint, hint;
    Rml::String allWord;     // «Якщо продати все: N z»
    int most = 0;            // the places for sale (the skill's level + 2)
    int focus = -1;          // the field that has the keys: 0 the sign's, 1 + a row its price's, -1 none
    gamefield::Caret caret;  // 3.0.27-beta.84 (F202): of that field, as the game has it
    std::set<uint32_t> prefilled;  // 3.0.24-beta.23: the sale's rows (ITEM_INFO) a remembered price was put in for
    std::string note;              // 3.0.24-beta.23: why our own packet was not sent - over the prices a while
    ULONGLONG noteUntil = 0;
    bool pad = false;              // 3.0.16-beta.39: the controller's row shown
    int padColumn = 0, padAt = 0;  // 0 the cart's, 1 the sale's; the row in its list
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

void hold(State& s, bool on) {
    s.shop.hold(kShop.now(), on, "vend setup: the game's shop window");
    s.stock.hold(kStock.now(), on, "vend setup: the game's window of the cart's things");
}

// 3.0.24-beta.23 (the spec's «Відкрити лавку»: «цены запоминаются»): the prices put on things, by the thing's number,
// kept in uaro-graphics\vend-prices.txt (core/vend_prices)
vendprices::Prices& prices() {
    static vendprices::Prices p;
    static bool read = false;
    if (!read) {
        read = true;
        std::string text;
        if (readTextFile(layout::join(gameDir(), layout::kVendPrices), text)) p.read(text);
    }
    return p;
}

uint32_t priceEdit(uint32_t window, int row) {
    return window && row >= 0 && row < kMostPlaces ? read32(window + kPriceEdits + 4 * uint32_t(row)) : 0;
}

// The price of the sale's `row`, as its field has it. 3.0.24-beta.23: a thing come into the sale with its field empty
// takes the price it was last put on for - once (the player may clear it after)
std::string priceIn(State& s, uint32_t window, int row, const gameitem::Thing& t, unsigned codePage) {
    const uint32_t edit = priceEdit(window, row);
    const std::string typed = gameedit::read(edit, codePage).text;
    if (!s.prefilled.insert(t.at).second || !typed.empty() || !edit) return typed;
    const long long kept = prices().priceOf(t.id);
    if (kept <= 0) return typed;
    const std::string digits = std::to_string(kept);
    gameedit::set(edit, digits);
    return digits;
}

std::string marketOf(int id) {
    std::vector<iw::Item> one(1);
    one[0].id = id;
    stashwatch::prices(one);
    return one[0].market;
}

// The cart's things, or - by the shop's `window` - those for sale, each with its price
void readSide(State& s, Side& side, uint32_t list, uint32_t window, unsigned codePage) {
    std::vector<WareView> views;
    side.rows.clear();
    side.infos.clear();
    for (const gameitem::Thing& t : gameitem::list(list)) {
        if (!t.id) continue;
        vs::Row r;
        r.id = t.id;
        r.count = t.count;
        r.place = t.index;
        WareView v;
        v.name = gameitem::name(t, codePage, &v.inside);
        if (t.refine > 0) v.name = "+" + std::to_string(t.refine) + " " + v.name;
        v.colour = infocardwin::nameHex(t.id, t.raw, uitheme::Group::Trade);
        v.icon = s.icons.of(clienttables::itemIcon(t.id, iw::iconSide(s.scale) * 3 / 4, 4 * s.scale));
        v.count = "\xC3\x97" + std::to_string(t.count);
        v.market = marketOf(t.id);
        if (window) {  // 3.0.18-beta.104 (R-K5QG6Z «окно с ценой маленькое»): grouped, the stack's sum by the count
            r.price = priceIn(s, window, int(side.rows.size()), t, codePage);
            const long long price = vs::priceOf(r.price);
            v.price = iw::grouped(price) + " z";
            if (price > 0 && r.count > 1)
                v.count += " \xC2\xB7 " + settings::fmt(say(Text::VendSetupTotal), {iw::grouped(price * r.count)});
        }
        side.rows.push_back(std::move(r));
        side.infos.push_back(t.at);
        views.push_back(std::move(v));
    }
    uikit::put(s.live.doc, window ? "sale" : "cart", side.views, std::move(views));
}

// 3.0.16-beta.39: the controller's buttons (A, B, X, Y, LB, RB as uaRO Pad's menu names them)
std::string padHint(const std::string& open, const std::string& cancel) {
    const auto b = [](size_t i) { return std::string(uapad::buttonLabel(i)); };
    return b(0) + " " + say(Text::VendSetupPadPut) + " \xC2\xB7 " + b(2) + " " + say(Text::VendSetupPadTake) +
           " \xC2\xB7 " + b(4) + "/" + b(5) + " " + say(Text::VendSetupPadPrice) + " \xC2\xB7 " + b(3) + " " + open +
           " \xC2\xB7 " + b(1) + " " + cancel;
}

// The game's two windows as they are now, in the markup's words
void fill(State& s, uint32_t window, unsigned codePage) {
    readSide(s, s.cart, kCartList, 0, codePage);
    readSide(s, s.sale, kSaleList, window, codePage);
    s.most = std::clamp(int32_t(read32(window + kPlaces)), 0, kMostPlaces);
    const uint32_t keys = gamewnd::focused(), signEdit = read32(window + kSignEdit);
    int focus = keys && keys == signEdit ? 0 : -1;
    for (int i = 0; i < kMostPlaces && keys && focus < 0; ++i)
        if (keys == priceEdit(window, i)) focus = 1 + i;
    long long all = 0;  // 3.0.18-beta.142: what the whole sale brings at its prices
    for (const vs::Row& r : s.sale.rows) all += vs::priceOf(r.price) * std::max(1, r.count);
    const bool noted = !s.note.empty() && GetTickCount64() < s.noteUntil;  // 3.0.24-beta.23
    const std::string open = say(Text::VendSetupOpen), cancel = say(Text::VendSetupCancel);
    uikit::Values(s.live.doc)(s.title, say(Text::VendSetupTitle))(s.signWord, say(Text::VendSetupSign))(
        s.sign, gameedit::read(signEdit, codePage).text)(s.cartWord, say(Text::VendSetupCart))(
        s.saleWord, settings::fmt(say(Text::VendSetupSale),
                                  {std::to_string(s.sale.rows.size()), std::to_string(s.most)}))(s.openWord, open)(
        s.cancelWord, cancel)(s.empty, say(Text::VendSetupEmpty))(
        s.priceHint, noted ? s.note : say(Text::VendSetupHint) + " \xC2\xB7 " + say(Text::ThingCardTip))(
        s.hint, s.pad ? padHint(open, cancel) : "")(s.focus, focus)(
        s.allWord, all > 0 ? settings::fmt(say(Text::VendSetupAll), {iw::grouped(all)}) : "");
    const gamefield::Field typed = gameedit::read(focus >= 0 ? keys : 0, codePage);
    if (s.caret.renew(focus >= 0 ? &typed : nullptr, GetTickCount64())) gameedit::dirty(s.live.doc);
}

Text refusal(vs::Refuse why) {  // 3.0.24-beta.23
    switch (why) {
        case vs::Refuse::NoSign: return Text::VendSetupNoSign;
        case vs::Refuse::Empty: return Text::VendSetupNoThings;
        case vs::Refuse::NoPrice: return Text::VendSetupNoPrice;
        case vs::Refuse::TooDear: return Text::VendSetupTooDear;
        default: return Text::VendSetupTooMany;
    }
}

// 3.0.24-beta.23 (the spec's «Відкрити лавку»: «цены запоминаются»): the prices put on, kept for the next shop - when
// the shop would open (nothing the server or the game would refuse)
void remember(State& s) {
    if (vs::refuseOpen(s.sign, s.sale.rows, s.most) != vs::Refuse::None) return;
    vendprices::Prices& p = prices();
    for (const vs::Row& r : s.sale.rows) p.remember(r.id, vs::priceOf(r.price));
    if (!writeFileAtomic(layout::join(gameDir(), layout::kVendPrices), p.text()) && s.told++ < 30)
        LOG_INFO("vend setup: the prices not kept (%s)", layout::kVendPrices);
}

// 3.0.24-beta.23 ([interface] vend_open_packets, the testers' box): the shop opened by our own packet 0x01b2 - the
// sign as typed (the game's code page), each thing's cart place, amount and price. The game's window closed first by
// its own «Скасувати» (nothing the server acts on: vending.c opens only with the flag 1); the server's answer
// (0x0136) opens the game's «Моя лавка» as before. What the server or the game would refuse is not sent: a line over
// the prices says why, the window stays.
void openOwn(State& s, uint32_t window) {
    const vs::Refuse why = vs::refuseOpen(s.sign, s.sale.rows, s.most);
    if (why != vs::Refuse::None || !uapad::runtime::healthy()) {
        s.note = say(why != vs::Refuse::None ? refusal(why) : Text::ItemsNotConnected);
        s.noteUntil = GetTickCount64() + 5000;
        if (s.told++ < 30) LOG_INFO("vend setup: our own packet not sent (%d)", int(why));
        return;
    }
    const std::string sign = gameedit::raw(read32(window + kSignEdit));
    const std::vector<itempackets::VendRow> rows = vs::rowsOf(s.sale.rows);
    gamewnd::press(window, kCancel);
    const bool sent = itemnet::openShop(sign, rows);
    if (s.told++ < 30)
        LOG_INFO("vend setup: «Відкрити лавку» by our own packet 0x01b2 - %zu thing(s), %s", rows.size(),
                 sent ? "sent" : "not sent (no connection)");
}

void button(State& s, int which) {
    const uint32_t window = kShop.now();
    if (!window) return;
    if (which == kOk) {
        remember(s);  // 3.0.24-beta.23
        return openOwn(s, window);  // our own packet (the game's own «Відкрити лавку» gone 3.0.26-beta.32)
    }
    if (s.told++ < 30) LOG_INFO("vend setup: «Скасувати» - the window's 0x%X", unsigned(which));
    gamewnd::press(window, which);
}

// A thing moved as the game's own drag does it: its drag begun (the mode's 0x5D / 0x5E), let go on the other window
// (its 0x26: it ends the drag)
void move(State& s, bool toSale, int place) {
    const uint32_t target = toSale ? kShop.now() : kStock.now();
    const uint32_t mode = gamemode::now();
    if (!target || !mode) return;
    gamemode::send(mode, toSale ? kCartDrag : kSaleDrag, place);
    const int kind = int32_t(read32(mode + kDragInfo));
    if (kind != (toSale ? kCartKind : kSaleKind)) {
        gamemode::tell(kEndDrag);
        if (s.told++ < 30) LOG_INFO("vend setup: the thing %d not moved - the game's drag kind %d", place, kind);
        return;
    }
    gamewnd::tell(target, kDropMsg);
    if (s.told++ < 30)
        LOG_INFO("vend setup: the thing %d %s (the game's own drop)", place, toSale ? "put up for sale" : "taken back");
}
void putUp(State& s, int row) {
    if (row >= 0 && row < int(s.cart.rows.size()) && int(s.sale.rows.size()) < s.most)
        move(s, true, s.cart.rows[size_t(row)].place);
}
void takeBack(State& s, int row) {
    if (row >= 0 && row < int(s.sale.rows.size())) move(s, false, s.sale.rows[size_t(row)].place);
}

void giveKeys(State& s, uint32_t edit, const char* what) {
    if (!edit) return;
    gamewnd::focus(edit);
    if (s.told++ < 30) LOG_INFO("vend setup: the keys to %s (the game's own field)", what);
}
void typeSign(State& s, const char* what) {
    if (const uint32_t window = kShop.now()) giveKeys(s, read32(window + kSignEdit), what);
}
void typePrice(State& s, int row, const char* what) {
    if (row >= 0 && row < int(s.sale.rows.size())) giveKeys(s, priceEdit(kShop.now(), row), what);
}

}  // namespace

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.turn(on, "vend setup: [interface] vend_setup");
    s.make("vend setup", kLive, [&s](Rml::DataModelConstructor& m) {
        uikit::rows<WareView>(m, "name", &WareView::name, "count", &WareView::count, "price", &WareView::price,
                              "icon", &WareView::icon, "market", &WareView::market, "inside", &WareView::inside,
                              "colour", &WareView::colour);
        m.Bind("cart", &s.cart.views);
        m.Bind("sale", &s.sale.views);
        m.Bind("title", &s.title);
        m.Bind("sign_word", &s.signWord);
        m.Bind("sign", &s.sign);
        m.Bind("cart_word", &s.cartWord);
        m.Bind("sale_word", &s.saleWord);
        m.Bind("open", &s.openWord);
        m.Bind("cancel", &s.cancelWord);
        m.Bind("empty", &s.empty);
        m.Bind("price_hint", &s.priceHint);
        m.Bind("all", &s.allWord);
        m.Bind("hint", &s.hint);
        m.Bind("focus", &s.focus);
        gameedit::bind(m, s.caret);
        uikit::on(m, "vt_card", [&s](Rml::Event& e, int sale, int row) {  // 3.0.18-beta.142: a right click - its card
            const std::vector<uint32_t>& infos = sale ? s.sale.infos : s.cart.infos;
            if (e.GetParameter<int>("button", 0) == 1 && row >= 0 && size_t(row) < infos.size())
                infocardwin::showItem(infos[size_t(row)]);
        });
        uikit::on(m, "vt_open", [&s] { button(s, kOk); });
        uikit::on(m, "vt_cancel", [&s] { button(s, kCancel); });
        uikit::on(m, "vt_sign", [&s] { typeSign(s, "the sign"); });
        uikit::on(m, "vt_cart", [&s](int row) { putUp(s, row); });
        uikit::on(m, "vt_price", [&s](int row) { typePrice(s, row, "a price"); });
        uikit::on(m, "vt_remove", [&s](int row) { takeBack(s, row); });
    });
    const bool world = inGameWorld();
    const uint32_t window = world ? kShop.now() : 0;
    if (world) hold(s, on);
    if (!s.open(on && window, game, k, targetWidth, targetHeight)) {
        s.prefilled.clear();  // 3.0.24-beta.23: a new shop's rows take their remembered prices again
        return;
    }
    if (s.fresh) LOG_INFO("vend setup: the game's shop opening - the new card shows it");
    s.pad = s.pad && uapad::runtime::navLook().shown;  // 3.0.27-beta.86: hidden by nothing since the live window
    fill(s, window, codePage);
    s.put([&s](int w, int h) { return cardplace::across(w, h, s.targetW, s.targetH, int(s.targetH * 0.18f)); });
    // 3.0.27-beta.86 (F212): the pad's row, unseen since the live window: the gold ring round it, its list after it
    s.padAt = std::clamp(s.padAt, 0, std::max(0, int((s.padColumn == 1 ? s.sale : s.cart).rows.size()) - 1));
    const int at = s.pad ? s.padAt : -1;
    if (s.padColumn == 1) s.live.follow("#sale .ware", at, "sale", true);
    else s.live.follow("#cart .ware", at, "cart", true);
}

bool shown() { return state().shown; }

void padCommand(PadCommand c) {
    State& s = state();
    if (!s.shown) return;
    if (!s.pad) {  // the first press only shows where it is
        s.pad = true;
        s.padColumn = s.cart.rows.empty() && !s.sale.rows.empty() ? 1 : 0;
        s.padAt = 0;
        if (c == PadCommand::Up || c == PadCommand::Down || c == PadCommand::Left || c == PadCommand::Right) return;
    }
    const bool sale = s.padColumn == 1;
    const int count = int((sale ? s.sale : s.cart).rows.size());
    switch (c) {
        case PadCommand::Up: s.padAt = std::max(0, s.padAt - 1); break;
        case PadCommand::Down: s.padAt = std::min(std::max(0, count - 1), s.padAt + 1); break;
        case PadCommand::Left: s.padColumn = 0; break;
        case PadCommand::Right: s.padColumn = 1; break;
        case PadCommand::Put:  // the cart's thing up for sale; on a sale's row its price field gets the keys
            if (sale) typePrice(s, s.padAt, "a price");
            else putUp(s, s.padAt);
            break;
        case PadCommand::Take:
            if (sale) takeBack(s, s.padAt);
            break;
        case PadCommand::Less:
        case PadCommand::More: {
            const uint32_t edit = sale && s.padAt < count ? priceEdit(kShop.now(), s.padAt) : 0;
            if (!edit) break;
            const std::string digits =
                vs::stepPrice(s.sale.rows[size_t(s.padAt)].price, c == PadCommand::More ? 1 : -1);
            gameedit::set(edit, digits);
            if (s.told++ < 30) LOG_INFO("vend setup: the pad set a price to %s", digits.c_str());
            break;
        }
        case PadCommand::Open: button(s, kOk); break;
        case PadCommand::Cancel: button(s, kCancel); break;
    }
}

bool close() {
    State& s = state();
    if (!s.shown) return false;
    button(s, kCancel);
    return true;
}

bool key(UINT m, WPARAM wp, LPARAM) {
    State& s = state();
    if (!s.shown || s.focus < 0) return false;
    const bool tab = wp == VK_TAB, enter = wp == VK_RETURN;
    if (m == WM_CHAR) return wp == '\t' || wp == '\r';  // the field's Tab and Enter ours (not typed into it)
    if (m != WM_KEYDOWN || (!tab && !enter)) return false;
    const int fields = 1 + int(s.sale.rows.size());  // the sign, then a price a thing for sale
    const bool back = tab && GetKeyState(VK_SHIFT) < 0;
    int next = s.focus + (back ? -1 : 1);
    if (enter && s.focus == 0 && s.sale.rows.empty()) return true;  // nothing to price yet
    if (next >= fields) next = enter ? fields - 1 : 0;              // Enter stops at the last price, Tab goes round
    if (next < 0) next = fields - 1;
    if (next == s.focus) return true;
    if (next == 0) typeSign(s, "the shop's name (Tab)");
    else typePrice(s, next - 1, enter ? "the next price (Enter)" : "the next price (Tab)");
    return true;
}

void beforeGameDraw() {
    State& s = state();
    if (s.on && inGameWorld()) hold(s, true);
}

LiveCard& card() { return state(); }

}  // namespace uagfx::win::vendsetupwin
