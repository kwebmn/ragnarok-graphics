#include "win/vend_shop.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "core/item_window.hpp"
#include "core/reference_index.hpp"
#include "core/settings/strings.hpp"
#include "core/vend_shop.hpp"
#include "pad/core/config/bindings.hpp"
#include "pad/win/runtime.hpp"
#include "win/client_tables.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/game_item.hpp"
#include "win/game_memory.hpp"
#include "win/game_wnd.hpp"
#include "win/info_card.hpp"
#include "win/item_net.hpp"
#include "win/live_card.hpp"
#include "win/log.hpp"
#include "win/reference_load.hpp"
#include "win/words.hpp"

namespace uagfx::win::vendshopwin {
namespace {

namespace vs = uagfx::vendshop;
using settings::Text;

// uaRO.exe's: the shop's two windows (its things' - the shop's account at + 0xA0: its message 0x1c - and the
// purchase's); the second one's buttons (0x76 «Купити»: the game mode's 0x5c - the purchase sent - and both windows
// deleted; 0x77 both deleted) and its refresh (0x17)
constexpr gamewnd::Known kThings{gamewnd::kManager + 0x14C, 0x69B510, 0x4B1F50};
constexpr gamewnd::Known kPurchase{gamewnd::kManager + 0x154, 0x69B640, 0x4B5170};
constexpr uint32_t kShopAccount = 0xA0;
constexpr int kCancelButton = 0x77, kRefresh = 0x17;
// The session: the shop's things and the purchase; the purchase's own add and take (thiscall: the session, an
// ITEM_INFO - matched by its number's words, its count added or taken) and their first bytes; the character's zeny
constexpr uint32_t kSession = 0x771148, kThingsList = kSession + 0xF64, kPurchaseList = kSession + 0xF88;
constexpr uint32_t kAdd = 0x629DA0, kTake = 0x629E90, kZeny = 0x772038;
constexpr uint8_t kAddBytes[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10, 0x53, 0x56, 0x57, 0x8B, 0xF9, 0x89};
constexpr uint8_t kTakeBytes[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10, 0x8B, 0x81, 0x88, 0x0F, 0x00, 0x00};
constexpr int kShiftMany = 10;
constexpr ULONGLONG kRefusedMs = 5000;
using ListFn = void(__attribute__((thiscall)) *)(uint32_t session, const uint8_t* info);
// 3.0.18-beta.138 (the owner: a thing not seen into): a ware's item card - the game's own (UI window 0xC, its
// message 0x18 an ITEM_INFO: the session's list node's, as «Обмін» shows its things), drawn in the new look
constexpr int kItemCard = 0xC, kShowItem = 0x18;

// 3.0.18-beta.89 (live windows, group 3): another player's shop a live window - its wares by flexbox with − /
// +, the sum, RmlUi's clicks
const char* kLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw vsw" data-style-background-color="ground">
<div class="head"><span class="title">{{title}}</span></div>
<span class="x ctl" data-event-click="vs_cancel()"><span class="cxa"></span><span class="cxb"></span></span>
<div class="list"><div class="ware ctl" data-for="r, i : rows" data-class-on="r.chosen > 0"
  data-event-mousedown="vs_press(i)"><img
  data-if="r.icon != ''" data-attr-src="r.icon"/>
<div class="wname ctl" data-event-click="vs_card(i)"><span class="name"
  data-style-color="r.colour">{{r.name}}</span><span
  class="inside"
  data-if="r.inside != ''">{{r.inside}}</span><span class="stock">{{r.stock}}</span></div>
<span class="price" data-class-bad="r.dear">{{r.price}}</span><span class="pm ctl"
  data-event-click="vs_less(i)">−</span><span
  class="n">{{r.chosen}}</span><span
  class="pm ctl" data-class-off="!r.can_more" data-event-click="vs_more(i)">+</span></div></div>
<div class="sums"><div class="srow"><span class="lbl">{{total_word}}</span><span class="val"
  data-class-bad="short">{{total}}</span></div>
<div class="srow"><span class="lbl">{{zeny_word}}</span><span class="val">{{zeny}}</span></div>
<div class="srow" data-if="weight != ''"><span class="lbl">{{weight_word}}</span><span class="val"
  data-class-bad="heavy">{{weight}}</span></div></div>
<div class="hint" data-if="hint != ''" data-class-bad="hint_bad">{{hint}}</div>
<div class="btns"><div class="btn ctl" data-event-click="vs_cancel()">{{cancel}}</div>
<div class="btn main ctl" data-class-off="!can_buy" data-event-click="vs_buy()">{{buy}}</div></div>
<div id="ring" class="ring"></div>
</body></rml>)RML";
struct RowView {
    Rml::String name, inside, stock, price, icon, colour = "#eef2f8";
    int chosen = 0;
    bool canMore = true, dear = false;  // 3.0.23-beta.1: + would add one; the zeny does not pay for one more
    bool operator==(const RowView& o) const {
        return name == o.name && inside == o.inside && stock == o.stock && price == o.price && icon == o.icon &&
               colour == o.colour && chosen == o.chosen && canMore == o.canMore && dear == o.dear;
    }
};

struct State : LiveCard {
    State() : LiveCard(winstack::Win::Vending) {}
    gamewnd::Hidden gameThings, gamePurchase;
    std::vector<gameitem::Thing> things;  // the shop's, and each one's row
    std::vector<vs::Row> rows;
    std::vector<RowView> views;
    uaui::Pictures icons;
    Rml::String title, totalWord, total, zenyWord, zeny, buyWord, cancelWord, hint;
    Rml::String weightWord, weight;  // 3.0.24-beta.21: «Вага після покупки» and its «X / Y» ("" not known)
    bool heavy = false, canBuy = false, shortOf = false;
    bool hintBad = false;     // 3.0.23-beta.1: the hint tells why + was refused
    std::string refusedHint;  // 3.0.23-beta.1: that line, shown kRefusedMs after the press
    ULONGLONG refusedAt = 0;
    cardplace::Top top;                     // 3.0.27-beta.82: the window's top, kept while it is open
    std::map<uint32_t, std::string> signs;  // the shops' signs by their merchants' accounts
    vs::Chosen chosen;        // 3.0.25-beta.27: the purchase by its things' places (the game's own list: by numbers)
    uint32_t chosenShop = 0;  // whose purchase it is (its merchant's account), 0 none
    long long have = 0;       // the character's zeny
    int focus = -1;           // the controller's row, -1 none
    int told = 0, cardsTold = 0;
    int known = -1;  // the purchase's add and take: 1 this build's, 0 not
};

State& state() {
    static State s;
    return s;
}

bool knownFunctions(State& s) {
    if (s.known >= 0) return s.known == 1;
    uint8_t a[sizeof kAddBytes] = {}, t[sizeof kTakeBytes] = {};
    s.known = readGame(kAdd, a, sizeof a) && std::memcmp(a, kAddBytes, sizeof a) == 0 &&
                      readGame(kTake, t, sizeof t) && std::memcmp(t, kTakeBytes, sizeof t) == 0
                  ? 1
                  : 0;
    if (!s.known) LOG_INFO("vending: the game's purchase list is not where this build has it - + and - do nothing");
    return s.known == 1;
}

void hold(State& s, bool on) {
    s.gameThings.hold(kThings.now(), on, "vending: the game's shop window");
    s.gamePurchase.hold(kPurchase.now(), on, nullptr);  // the second of the two: told of by the first
}

// The shop's things, each with how many of it the purchase has - by its place in the shop. 3.0.25-beta.27 (a player via
// the owner 10.12: «если на вендинге есть одинаковые итемы в продаже, то когда чел тянит одну штуку, то в корзину
// перетягиваются все такие же»): it was the game's own list matched by the number's words - every thing of one number
// showed the count, the total counted each, «Купити» by our own packet bought each
void readShop(State& s) {
    s.things = gameitem::list(kThingsList);
    s.things.erase(std::remove_if(s.things.begin(), s.things.end(), [](const auto& t) { return !t.id; }),
                   s.things.end());
    s.rows.clear();
    const auto refs = reference::index();
    for (const gameitem::Thing& t : s.things) {
        vs::Row r;
        r.index = t.index;
        r.id = t.id;
        r.stock = t.count;
        r.price = t.price;
        if (refs) {  // 3.0.24-beta.21: one's weight (the reference pack's tenths)
            const auto w = refs->items.find(t.id);
            if (w != refs->items.end()) r.weight = w->second.weight;
        }
        s.rows.push_back(r);
    }
    vs::applyChosen(s.rows, s.chosen);
}

// A shop shown anew (its things read): its purchase as the game's own list has it - a node by its place, when the
// shop's thing there is of the node's number (one node a number; the game clears its list at its «Купити» and
// «Скасувати» and the shop's end - FUN_0061e4c0 - a node of another shop's not taken)
void seedChosen(State& s, uint32_t account) {
    s.chosenShop = account;
    s.chosen.clear();
    for (const gameitem::Thing& b : gameitem::list(kPurchaseList))
        for (const vs::Row& r : s.rows)
            if (b.count > 0 && r.index == b.index && r.id == b.id) s.chosen[b.index] += b.count;
    vs::applyChosen(s.rows, s.chosen);
    if (!s.chosen.empty() && s.told++ < 40)
        LOG_INFO("vending: the game's own purchase had %zu thing(s) - taken by their places", s.chosen.size());
}

void showCard(State& s, int row, const char* by) {
    if (row < 0 || row >= int(s.things.size())) {
        if (s.cardsTold++ < 10) LOG_INFO("vending: no card for the line %d (%s) - its thing not known", row, by);
        return;
    }
    const gameitem::Thing& t = s.things[size_t(row)];
    const uint32_t window = gamewnd::make(kItemCard);
    if (window) gamewnd::tell(window, kShowItem, int(t.at));
    if (s.cardsTold++ < 10)
        LOG_INFO("vending: #%d's card (%s)%s", t.id, by, window ? "" : " - the game's item card window not made");
}

// The session's own add or take of a thing, `n` of it; the purchase window's list and total made again from its
void change(const gameitem::Thing& t, uint32_t how, int n) {
    uint8_t info[iteminfo::kSize];
    std::memcpy(info, t.raw, sizeof info);
    const uint32_t count = uint32_t(n);
    std::memcpy(info + 0x10, &count, 4);
    reinterpret_cast<ListFn>(uintptr_t(how))(kSession, info);
    if (const uint32_t w = kPurchase.now()) gamewnd::tell(w, kRefresh);
}

void refuse(State& s, const std::string& why) {
    s.refusedHint = why;
    s.refusedAt = why.empty() ? 0 : GetTickCount64();
}

// One more of a shop's thing (or `many`, as far as the shop and the zeny go) into the purchase - the session's own add
void more(State& s, int row, int many) {
    if (row < 0 || row >= int(s.rows.size()) || !knownFunctions(s)) return;
    const vs::Row r = s.rows[size_t(row)];
    const long long sum = vs::total(s.rows), zeny = int32_t(read32(kZeny));
    int n = 0;
    vs::Row probe = r;
    while (n < many && vs::canAdd(probe, sum + probe.price * n, zeny)) ++n, ++probe.chosen;
    if (!n) {  // 3.0.23-beta.1 (R-DBGBHJ «не могу купить»): said why, not nothing
        const bool dear = vs::refusal(r, sum, zeny) == vs::Refusal::Zeny;
        refuse(s, dear ? settings::fmt(say(Text::VendShortZeny), {vs::money(sum + r.price), vs::money(zeny)})
                       : say(Text::VendNoMore));
        if (s.told++ < 40)
            LOG_INFO("vending: #%d + refused - %s (the purchase %lld z, the zeny %lld z)", r.id,
                     dear ? "the zeny does not pay for it" : "the shop has no more", sum, zeny);
        return;
    }
    change(s.things[size_t(row)], kAdd, n);
    s.chosen[r.index] += n;  // 3.0.25-beta.27: by its place
    if (s.told++ < 40) LOG_INFO("vending: #%d +%d into the purchase (the session's own add)", r.id, n);
    readShop(s);
}

void less(State& s, int row, int many) {
    if (row < 0 || row >= int(s.rows.size()) || !knownFunctions(s)) return;
    const vs::Row r = s.rows[size_t(row)];
    const int n = std::min(many, r.chosen);
    if (n <= 0) return;
    change(s.things[size_t(row)], kTake, n);
    if ((s.chosen[r.index] -= n) <= 0) s.chosen.erase(r.index);  // 3.0.25-beta.27: by its place
    if (s.told++ < 40) LOG_INFO("vending: #%d -%d out of the purchase (the session's own take)", r.id, n);
    readShop(s);
}

void cancel(State& s) {
    const uint32_t w = kPurchase.now();
    if (!w) return;
    if (s.told++ < 40)
        LOG_INFO("vending: «Скасувати» - the game's purchase window's 0x%X (%d things, %lld zeny)",
                 unsigned(kCancelButton), int(s.rows.size()), vs::total(s.rows));
    gamewnd::press(w, kCancelButton);
}

// 3.0.24-beta.18 (items via packets, stage 4 «Лавка»): «Купити» - the chosen things in our own purchasereq (0x0134:
// the merchant's account, {amount, place}); the game's own purchase window's button gone 3.0.26-beta.32
void buy(State& s, const char* by) {
    const long long sum = vs::total(s.rows);
    if (sum <= 0 || sum > s.have) return;
    const uint32_t window = kThings.now();
    const uint32_t merchant = window ? read32(window + kShopAccount) : 0;
    const itempackets::Pairs rows = vs::picks(s.rows);  // 3.0.25-beta.27: each chosen place its own
    if (!merchant || rows.empty()) return;
    const bool sent = itemnet::vend(merchant, rows) == itemactions::Result::Sent;
    if (s.told++ < 40)
        LOG_INFO("vending: %s - %zu row(s) for %lld z by the driver's own purchase (merchant %u): %s", by, rows.size(),
                 sum, unsigned(merchant), sent ? "sent, the things awaited" : "not sent");
    if (!sent) refuse(s, itemnet::lastWords());
}

// The shop and the purchase as they are now, in the markup's words; `padNow`: played with the controller
void fill(State& s, uint32_t account, bool padNow, unsigned codePage) {
    const long long sum = vs::total(s.rows);
    std::vector<RowView> views;
    for (size_t i = 0; i < s.rows.size(); ++i) {
        const vs::Row& r = s.rows[i];
        const gameitem::Thing& t = s.things[i];
        RowView v;
        v.name = gameitem::name(t, codePage, &v.inside);
        if (t.refine > 0) v.name = "+" + std::to_string(t.refine) + " " + v.name;
        v.colour = infocardwin::nameHex(t.id, t.raw, uitheme::Group::Trade);
        v.icon = s.icons.of(clienttables::itemIcon(t.id, itemwin::iconSide(s.scale), 4 * s.scale));
        v.stock = settings::fmt(say(Text::VendStock), {std::to_string(r.stock)});
        v.price = vs::money(r.price) + " z";
        v.chosen = r.chosen;
        const vs::Refusal why = vs::refusal(r, sum, s.have);  // 3.0.23-beta.1
        v.canMore = why == vs::Refusal::None;
        v.dear = why == vs::Refusal::Zeny;
        views.push_back(std::move(v));
    }
    uikit::put(s.live.doc, "rows", s.views, std::move(views));
    // 3.0.24-beta.21 (the spec's «Лавка торговця»: «вес после покупки»): the character's weight with the chosen,
    // red past the most - the purchase not offered then (the server would refuse it as too heavy)
    charstatus::Status st;
    const bool weighed = readOwnStatus(st) && st.weightMost > 0;
    const bool heavy = weighed && vs::tooHeavy(s.rows, st.weight, st.weightMost);
    const auto sign = s.signs.find(account);
    const bool refused = s.refusedAt && GetTickCount64() - s.refusedAt < kRefusedMs;
    const std::string hint =
        refused ? s.refusedHint
        : padNow ? settings::fmt(say(Text::VendPadHint),
                                 {uapad::buttonLabel(0), uapad::buttonLabel(2), uapad::buttonLabel(3),
                                  uapad::runtime::look().sony ? "Options" : "Start"})  // .138: Start buys
                 : say(Text::VendCardTip);  // 3.0.18-beta.138: the mouse's way to the card told
    uikit::Values(s.live.doc)(s.title, sign != s.signs.end() && !sign->second.empty()
                                           ? utf8Of(widened(sign->second, codePage))
                                           : say(Text::VendTitle))(s.totalWord, say(Text::VendTotal))(
        s.total, vs::money(sum) + " z")(s.zenyWord, say(Text::VendZeny))(s.zeny, vs::money(s.have) + " z")(
        s.weightWord, say(Text::ShopWeightBuy))(
        s.weight, weighed ? vs::money(vs::weightAfter(s.rows, st.weight)) + " / " + vs::money(st.weightMost) : "")(
        s.heavy, heavy)(s.buyWord, say(Text::VendBuy))(s.cancelWord, say(Text::MsgCancel))(s.hint, hint)(
        s.hintBad, refused)(s.canBuy, sum > 0 && sum <= s.have && !heavy)(s.shortOf, sum > s.have);
}

}  // namespace

void packet(const packets::Event& e) {
    const auto* sign = std::get_if<packets::ShopSign>(&e);
    if (!sign) return;
    State& s = state();
    if (sign->title.empty()) s.signs.erase(sign->account);
    else if (s.signs.size() < 500) s.signs[sign->account] = sign->title;
}

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.turn(on, "vending: [interface] vending");
    s.make("vend shop", kLive, [&s](Rml::DataModelConstructor& m) {
        uikit::rows<RowView>(m, "name", &RowView::name, "stock", &RowView::stock, "price", &RowView::price, "icon",
                             &RowView::icon, "inside", &RowView::inside, "colour", &RowView::colour, "chosen",
                             &RowView::chosen, "can_more", &RowView::canMore, "dear", &RowView::dear);
        m.Bind("rows", &s.views);
        m.Bind("title", &s.title);
        m.Bind("total_word", &s.totalWord);
        m.Bind("total", &s.total);
        m.Bind("zeny_word", &s.zenyWord);
        m.Bind("zeny", &s.zeny);
        m.Bind("weight_word", &s.weightWord);  // 3.0.24-beta.21
        m.Bind("weight", &s.weight);
        m.Bind("heavy", &s.heavy);
        m.Bind("buy", &s.buyWord);
        m.Bind("cancel", &s.cancelWord);
        m.Bind("hint", &s.hint);
        m.Bind("can_buy", &s.canBuy);
        m.Bind("short", &s.shortOf);
        m.Bind("hint_bad", &s.hintBad);
        const auto many = [] { return (GetKeyState(VK_SHIFT) & 0x8000) ? kShiftMany : 1; };
        uikit::on(m, "vs_more", [&s, many](int row) { more(s, row, many()); });
        uikit::on(m, "vs_less", [&s, many](int row) { less(s, row, many()); });
        uikit::on(m, "vs_card", [&s](int row) { showCard(s, row, "its name pressed"); });  // 3.0.18-beta.138
        // 3.0.24-beta.6 (R-AR8CRT «вот лавка, не могу прочитать описание предметов»: a right press on a ware, as the
        // game's own windows take it, did nothing - the card opened on its name's left click alone): the right
        // button anywhere on a ware's line opens its card
        uikit::on(m, "vs_press", [&s](Rml::Event& e, int row) {
            if (e.GetParameter<int>("button", 0) == 1) showCard(s, row, "a right press on its line");
        });
        uikit::on(m, "vs_buy", [&s] { buy(s, "a click on «Купити»"); });  // 3.0.24-beta.18: our own purchase
        uikit::on(m, "vs_cancel", [&s] { cancel(s); });
    });
    const bool world = inGameWorld();
    if (world) hold(s, on);
    const uint32_t window = world && kPurchase.now() ? kThings.now() : 0;
    if (!s.open(on && window, game, k, targetWidth, targetHeight)) {
        s.top.shut();
        s.chosenShop = 0;  // 3.0.25-beta.27: shown again - its purchase read anew from the game's own list
        s.chosen.clear();
        return;
    }
    const uint32_t account = read32(window + kShopAccount);
    if (s.fresh) {
        s.focus = -1;
        LOG_INFO("vending: a shop open (its merchant's account %u) - «Лавка» shows it", unsigned(account));
    }
    readShop(s);
    if (account != s.chosenShop) seedChosen(s, account);  // 3.0.25-beta.27
    s.have = int32_t(read32(kZeny));
    // 3.0.24-beta.18: our purchase's answer - the things came: the shop closed by its own cancel; refused or
    // unanswered: why, in the hint's place
    itemnet::frame();
    if (const int answer = itemnet::takeVendAnswer(); answer == 0) cancel(s);
    else if (answer != -2) refuse(s, itemnet::lastWords());
    const bool padNow = uapad::runtime::navLook().shown;  // .210: the keys too
    if (!padNow) s.focus = -1;
    else if (!s.rows.empty()) s.focus = std::clamp(s.focus, 0, int(s.rows.size()) - 1);
    fill(s, account, padNow, codePage);
    s.put([&s](int w, int h) {
        const int opened = cardplace::middle(w, h, s.targetW, s.targetH).y;
        return cardplace::across(w, h, s.targetW, s.targetH, s.top.of(opened));
    });
    s.live.follow(".ware", s.focus, std::to_string(s.chosenShop), true);  // 3.0.27-beta.86: the pad's row seen
}

bool close() {
    State& s = state();
    if (!s.shown) return false;
    cancel(s);
    return true;
}

void beforeGameDraw() {
    State& s = state();
    if (s.on && inGameWorld()) hold(s, true);
}

void padCommand(PadCommand c) {
    State& s = state();
    if (!s.shown) return;
    switch (c) {
        case PadCommand::Up: s.focus = std::max(0, s.focus - 1); break;
        case PadCommand::Down: s.focus = std::min(std::max(0, int(s.rows.size()) - 1), s.focus + 1); break;
        case PadCommand::More: more(s, s.focus, 1); break;
        case PadCommand::Less: less(s, s.focus, 1); break;
        case PadCommand::Buy: buy(s, "the controller's Buy"); break;
        case PadCommand::Cancel: cancel(s); break;
        case PadCommand::Card: showCard(s, s.focus, "the controller's Y"); break;
    }
}

LiveCard& card() { return state(); }

}  // namespace uagfx::win::vendshopwin
