#include "win/vend_shop.hpp"

#include <windowsx.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "core/card_names.hpp"
#include "core/window_stack.hpp"
#include "core/hotbar_panel.hpp"
#include "core/item_window.hpp"
#include "core/settings/strings.hpp"
#include "core/ui_style.hpp"
#include "core/vend_shop.hpp"
#include "core/reference_index.hpp"
#include "pad/core/config/bindings.hpp"
#include "pad/win/game_window.hpp"
#include "pad/win/runtime.hpp"
#include "win/client_tables.hpp"
#include "win/game_memory.hpp"
#include "win/info_card.hpp"
#include "win/item_net.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/log.hpp"
#include "win/reference_load.hpp"
#include "win/picture_draw.hpp"
#include "win/real_ddraw.hpp"
#include "win/ui_cost.hpp"
#include "win/window_input.hpp"
#include "win/window_shadow.hpp"
#include "win/uaui.hpp"
#include "win/ui_live.hpp"
#include "win/ui_sheet.hpp"
#include "win/words.hpp"

namespace uagfx::win::vendshopwin {
namespace {

namespace vs = uagfx::vendshop;
namespace iw = uagfx::itemwin;
using uapad::gamewindow::Blocker;

// uaRO.exe's: the shop's two windows (where the manager keeps them, their classes and SendMsgs; the shop's account at
// the things' window + 0xA0 - its message 0x1c), a window's shown flag; the purchase window's buttons (0x76 «Купити»:
// the game mode's 0x5c - the purchase sent - and both windows deleted; 0x77 both deleted) and its refresh (0x17)
constexpr uint32_t kWindowMgr = 0x727ED8, kThingsAt = kWindowMgr + 0x14C, kThingsClass = 0x69B510;
constexpr uint32_t kThingsSend = 0x4B1F50, kBuyAt = kWindowMgr + 0x154, kBuyClass = 0x69B640, kBuySend = 0x4B5170;
constexpr uint32_t kShopAccount = 0xA0, kShown = 0x38, kSendMsgSlot = 0x94;
constexpr int kButtonMsg = 6, kBuyButton = 0x76, kCancelButton = 0x77, kRefresh = 0x17;
// The session: the shop's things (+0xF64, their count +0xF68) and the purchase (+0xF88, +0xF8C) - a node's ITEM_INFO
// at +8 (its type +0, its place +8, how many +0x10, the price +0x18, the item's number as words +0x30 / +0x34, known
// +0x3C, refined +0x40); the purchase's own add and take (thiscall: the session, an ITEM_INFO - matched by its
// number's words, its count added or taken) and their first bytes; the character's zeny
constexpr uint32_t kSession = 0x771148, kThings = kSession + 0xF64, kPurchase = kSession + 0xF88, kInfo = 8;
constexpr uint32_t kAdd = 0x629DA0, kTake = 0x629E90, kZeny = 0x772038;
constexpr uint8_t kAddBytes[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10, 0x53, 0x56, 0x57, 0x8B, 0xF9, 0x89};
constexpr uint8_t kTakeBytes[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10, 0x8B, 0x81, 0x88, 0x0F, 0x00, 0x00};
constexpr size_t kInfoSize = 0x48, kMostNodes = 200;
constexpr int kShiftMany = 10;
using ListFn = void(__attribute__((thiscall)) *)(uint32_t session, const uint8_t* info);

struct Thing {
    vs::Row row;
    uint8_t info[kInfoSize] = {};  // its ITEM_INFO as the session has it (its words' pointer the session's)
    std::string digits;            // the item's number as the game keeps it (the purchase matched by it)
    uint32_t at = 0;               // 3.0.18-beta.138: its ITEM_INFO in the game (the item card shows it)
};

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
struct VendRowView {
    Rml::String name, inside, stock, price, icon, colour = "#eef2f8";
    int chosen = 0;
    bool canMore = true, dear = false;  // 3.0.23-beta.1: + would add one; the zeny does not pay for one more
};

bool g_packets = false;  // 3.0.24-beta.18: [interface] vend_packets

struct State {
    uilive::Window live;  // 3.0.18-beta.81
    std::vector<VendRowView> rowViews;
    std::map<const panel::Picture*, std::string> iconPrev;
    Rml::String title, totalWord, total, zenyWord, zeny, buy, cancel, hint, ground = "#10141cf0";
    Rml::String weightWord, weight;  // 3.0.24-beta.21: «Вага після покупки» and its «X / Y» ("" not known)
    bool heavy = false;
    bool canBuy = false, shortOf = false;
    bool hintBad = false;          // 3.0.23-beta.1: the hint tells why + was refused
    std::string refusedHint;       // 3.0.23-beta.1: that line, shown kRefusedMs after the press
    ULONGLONG refusedAt = 0;
    uisheet::Sheet sheet;  // 3.0.18-beta.30: the window drawn by uaUI
    int sheetGen = 0;
    bool sheetShown = false;
    uint32_t uiAccount = 0;  // the shop's whose words the sheet says
    WindowShadow shadow;
    bool on = false, shown = false, hid = false;
    unsigned codePage = 0;
    float k = 0, scale = 1;
    int targetW = 0, targetH = 0;
    std::map<uint32_t, std::string> signs;  // the shops' signs by their merchants' accounts
    std::vector<Thing> things;
    std::vector<vs::Row> rows;
    vs::Chosen chosen;        // 3.0.25-beta.27: the purchase by its things' places (the game's own list: by numbers)
    uint32_t chosenShop = 0;  // whose purchase it is (its merchant's account), 0 none
    vs::Show show;
    vs::Layout layout;
    std::string key;
    panel::Picture picture;
    uint32_t texture = 0;
    int texW = 0, texH = 0;
    bool upload = false;
    bool padNow = false;
    int told = 0;
    int known = -1;  // the purchase's add and take: 1 this build's, 0 not
    int cardsTold = 0;  // 3.0.18-beta.138
};

State& state() {
    static State s;
    return s;
}

uint32_t rd32(const uint8_t* p, size_t at) {
    uint32_t v = 0;
    std::memcpy(&v, p + at, 4);
    return v;
}

uint32_t gameWindow(uint32_t at, uint32_t cls, uint32_t send) {
    const uint32_t w = read32(at);
    return w && read32(w) == cls && read32(read32(w) + kSendMsgSlot) == send ? w : 0;
}

uint32_t thingsWindow() { return gameWindow(kThingsAt, kThingsClass, kThingsSend); }
uint32_t buyWindow() { return gameWindow(kBuyAt, kBuyClass, kBuySend); }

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

void holdOne(uint32_t window, bool on, bool& hid) {
    if (!window) return;
    if (on) {
        if (read32(window + kShown) && write32(window + kShown, 0)) hid = true;
    } else if (hid) {
        write32(window + kShown, 1);
    }
}

void hold(State& s, bool on) {
    const uint32_t a = thingsWindow(), b = buyWindow();
    if (!a && !b) {
        s.hid = false;
        return;
    }
    bool hid = s.hid;
    holdOne(a, on, hid);
    holdOne(b, on, hid);
    if (!on) hid = false;
    if (hid && !s.hid) LOG_INFO("vending: the game's shop windows hidden for «Лавка» (their shown flags 0)");
    s.hid = hid;
}

// A session list's things: their ITEM_INFOs and the item's number as words
std::vector<Thing> readList(const State& s, uint32_t headAt) {
    std::vector<Thing> out;
    const auto& names = clienttables::itemNames();
    const auto& unknown = clienttables::unknownNames();
    const auto& files = clienttables::itemFiles();
    const uint32_t head = read32(headAt);
    if (!head) return out;
    uint32_t node = read32(head);
    for (size_t n = 0; node && node != head && n < kMostNodes; ++n, node = read32(node)) {
        Thing t;
        if (!readGame(node + kInfo, t.info, sizeof t.info)) break;
        const uint32_t ptr = rd32(t.info, 0x30), len = rd32(t.info, 0x34);
        if (!ptr || !len || len > 16) continue;
        char digits[17] = {};
        if (!readGame(ptr, digits, len)) continue;
        t.digits.assign(digits, len);
        vs::Row& r = t.row;
        r.index = int(rd32(t.info, 0x08));
        r.id = std::atoi(digits);
        r.stock = int(rd32(t.info, 0x10));
        r.price = int32_t(rd32(t.info, 0x18));
        if (const auto refs = reference::index()) {  // 3.0.24-beta.21: one's weight (the reference pack's tenths)
            const auto w = refs->items.find(r.id);
            if (w != refs->items.end()) r.weight = w->second.weight;
        }
        const int refine = int(rd32(t.info, 0x40));
        r.refine = refine > 0 && refine <= 20 ? refine : 0;
        const bool identified = t.info[0x3C] != 0;
        const std::string id = std::to_string(r.id);
        std::string words;
        if (!identified) {
            const auto u = unknown.find(id);
            if (u != unknown.end()) words = u->second;
        }
        if (words.empty()) {
            const auto w = names.find(id);
            if (w != names.end()) words = w->second;
        }
        r.name = words.empty() ? "#" + id : utf8Of(widened(hotbar::spaced(words), s.codePage));
        // 3.0.18-beta.118 (the owner: «в вендинге не видно карт»): its cards in its name, as the game names it
        r.name = cardnames::namedFromInfo(r.name, t.info, clienttables::cardWords());
        // 3.0.18-beta.138 (the owner: things in a shop not seen into): its slots, its cards' line; .142 the forged's
        // maker (win/info_card describe)
        infocardwin::describe(t.info, r.id, s.codePage, r.name, r.inside);
        r.colour = infocardwin::nameHex(r.id, t.info, uitheme::Group::Trade);  // .144
        t.at = node + kInfo;
        const auto f = files.find(id);
        if (f != files.end()) r.icon = clienttables::icon(f->second, iw::iconSide(s.scale), 4 * s.scale);
        out.push_back(std::move(t));
    }
    return out;
}

// The shop's things, each with how many of it the purchase has - by its place in the shop. 3.0.25-beta.27 (a player via
// the owner 10.12: «если на вендинге есть одинаковые итемы в продаже, то когда чел тянит одну штуку, то в корзину
// перетягиваются все такие же»): it was the game's own list matched by the number's words - every thing of one number
// showed the count, the total counted each, «Купити» by our own packet bought each
void readShop(State& s) {
    s.things = readList(s, kThings);
    s.rows.clear();
    for (const Thing& t : s.things) s.rows.push_back(t.row);
    vs::applyChosen(s.rows, s.chosen);
}

// A shop shown anew (its things read): its purchase as the game's own list has it - a node by its place, when the
// shop's thing there is of the node's number (one node a number; the game clears its list at its «Купити» and
// «Скасувати» and the shop's end - FUN_0061e4c0 - a node of another shop's not taken)
void seedChosen(State& s, uint32_t account) {
    s.chosenShop = account;
    s.chosen.clear();
    for (const Thing& b : readList(s, kPurchase))
        for (const Thing& t : s.things)
            if (b.row.stock > 0 && t.row.index == b.row.index && t.digits == b.digits)
                s.chosen[b.row.index] += b.row.stock;
    vs::applyChosen(s.rows, s.chosen);
    if (!s.chosen.empty() && s.told++ < 40)
        LOG_INFO("vending: the game's own purchase had %zu thing(s) - taken by their places", s.chosen.size());
}

// 3.0.18-beta.138 (the owner: a thing not seen into): a ware's item card - the game's own (UI window 0xC, its
// message 0x18 an ITEM_INFO: the session's list node's, as «Обмін» shows its things), drawn in the new look
constexpr int kItemCard = 0xC, kShowItem = 0x18;
constexpr uint32_t kMakeWindow = 0x4D42D0;
using MakeFn = uint32_t(__attribute__((thiscall)) *)(uint32_t mgr, int id);
using ShowFn = int(__attribute__((thiscall)) *)(uint32_t self, uint32_t sender, int msg, int a, int b, int c);
void card(State& s, int row, const char* by) {
    if (row < 0 || row >= int(s.things.size()) || !s.things[size_t(row)].at) {
        if (s.cardsTold++ < 10) LOG_INFO("vending: no card for the line %d (%s) - its thing not known", row, by);
        return;
    }
    const uint32_t window = reinterpret_cast<MakeFn>(uintptr_t(kMakeWindow))(kWindowMgr, kItemCard);
    const uint32_t send = window ? read32(read32(window) + kSendMsgSlot) : 0;
    if (!send) {
        if (s.cardsTold++ < 10) LOG_INFO("vending: no card (%s) - the game's item card window not made", by);
        return;
    }
    reinterpret_cast<ShowFn>(uintptr_t(send))(window, 0, kShowItem, int(s.things[size_t(row)].at), 0, 0);
    if (s.cardsTold++ < 10) LOG_INFO("vending: %s's card (%s)", s.rows[size_t(row)].name.c_str(), by);
}

vs::Texts texts(const State& s, uint32_t account) {
    vs::Texts t;
    const auto sign = s.signs.find(account);
    t.title = sign != s.signs.end() && !sign->second.empty() ? utf8Of(widened(sign->second, s.codePage))
                                                              : say(settings::Text::VendTitle);
    t.stock = say(settings::Text::VendStock);
    t.total = say(settings::Text::VendTotal);
    t.zeny = say(settings::Text::VendZeny);
    t.buy = say(settings::Text::VendBuy);
    t.cancel = say(settings::Text::MsgCancel);
    if (s.padNow) {
        std::string hint = say(settings::Text::VendPadHint);
        const char* const labels[4] = {uapad::buttonLabel(0), uapad::buttonLabel(2), uapad::buttonLabel(3),
                                       uapad::runtime::look().sony ? "Options" : "Start"};  // .138: Start buys
        const char* const marks[4] = {"{1}", "{2}", "{3}", "{4}"};
        for (int i = 0; i < 4; ++i)
            if (const size_t at = hint.find(marks[i]); at != std::string::npos) hint.replace(at, 3, labels[i]);
        t.hint = hint;
    } else {
        t.hint = say(settings::Text::VendCardTip);  // 3.0.18-beta.138: the mouse's way to the card told
    }
    return t;
}

void render(State& s, uint32_t account) {
    s.uiAccount = account;
    ++s.sheetGen;
}

void block(const State& s, HWND game) {
    RECT client{};
    if (s.targetW <= 0 || s.targetH <= 0 || !GetClientRect(game, &client)) return;
    panel::Box b = s.layout.glass;
    float x0 = float(s.layout.x) + b.x, y0 = float(s.layout.y) + b.y;
    int lx = 0, ly = 0, lw = 0, lh = 0;  // 3.0.18-beta.81: the live window's own box
    if (s.live.box(lx, ly, lw, lh)) x0 = float(lx), y0 = float(ly), b.w = float(lw), b.h = float(lh);
    const RECT r = clientBox(client, s.targetW, s.targetH, x0, y0, b.w, b.h);
    uapad::gamewindow::setBlocked(Blocker::Vending, game, &r, false);
}

void hide(State& s) {
    if (s.shown) uapad::gamewindow::setBlocked(Blocker::Vending, nullptr, nullptr, false);
    s.shown = false;
    s.chosenShop = 0;  // 3.0.25-beta.27: shown again - its purchase read anew from the game's own list
    s.chosen.clear();
}

void refresh() {  // the purchase window's own list and total made again from the session's
    if (const uint32_t w = buyWindow()) reinterpret_cast<SendMsgFn>(uintptr_t(kBuySend))(w, 0, kRefresh, 0, 0, 0);
}

// One more of a shop's thing (or `many`, as far as the shop and the zeny go) into the purchase - the session's own add
void more(State& s, int row, int many) {
    if (row < 0 || row >= int(s.things.size()) || !knownFunctions(s)) return;
    const vs::Row& r = s.things[size_t(row)].row;
    if (!g_packets && vs::sameNumberChosen(s.rows, row)) {  // 3.0.25-beta.27: the game's own list holds one place a
        s.refusedHint = say(settings::Text::VendOneOfSame);  // number - its «Купити» would buy the other one twice
        s.refusedAt = GetTickCount64();
        if (s.told++ < 40) LOG_INFO("vending: #%d + refused - another of its number in the game's own purchase", r.id);
        s.key.clear();
        return;
    }
    const long long sum = vs::total(s.rows), zeny = int32_t(read32(kZeny));
    int n = 0;
    vs::Row probe = s.rows[size_t(row)];
    while (n < many && vs::canAdd(probe, sum + probe.price * n, zeny)) {
        ++n;
        ++probe.chosen;
    }
    if (!n) {  // 3.0.23-beta.1 (R-DBGBHJ «не могу купить»): said why, not nothing
        const vs::Refusal why = vs::refusal(s.rows[size_t(row)], sum, zeny);
        if (why == vs::Refusal::Zeny) {
            std::string line = say(settings::Text::VendShortZeny);
            const std::string need = vs::money(sum + s.rows[size_t(row)].price), have = vs::money(zeny);
            if (const size_t p = line.find("{1}"); p != std::string::npos) line.replace(p, 3, need);
            if (const size_t p = line.find("{2}"); p != std::string::npos) line.replace(p, 3, have);
            s.refusedHint = line;
        } else {
            s.refusedHint = say(settings::Text::VendNoMore);
        }
        s.refusedAt = GetTickCount64();
        if (s.told++ < 40)
            LOG_INFO("vending: #%d + refused - %s (the purchase %lld z, the zeny %lld z)", r.id,
                     why == vs::Refusal::Zeny ? "the zeny does not pay for it" : "the shop has no more", sum, zeny);
        s.key.clear();
        return;
    }
    uint8_t info[kInfoSize];
    std::memcpy(info, s.things[size_t(row)].info, sizeof info);
    const uint32_t count = uint32_t(n);
    std::memcpy(info + 0x10, &count, 4);
    reinterpret_cast<ListFn>(uintptr_t(kAdd))(kSession, info);
    s.chosen[r.index] += n;  // 3.0.25-beta.27: by its place
    refresh();
    if (s.told++ < 40) LOG_INFO("vending: #%d +%d into the purchase (the session's own add)", r.id, n);
    readShop(s);
    s.key.clear();
}

void less(State& s, int row, int many) {
    if (row < 0 || row >= int(s.things.size()) || !knownFunctions(s)) return;
    const vs::Row& r = s.rows[size_t(row)];
    const int n = std::min(many, r.chosen);
    if (n <= 0) return;
    uint8_t info[kInfoSize];
    std::memcpy(info, s.things[size_t(row)].info, sizeof info);
    const uint32_t count = uint32_t(n);
    std::memcpy(info + 0x10, &count, 4);
    reinterpret_cast<ListFn>(uintptr_t(kTake))(kSession, info);
    if ((s.chosen[r.index] -= n) <= 0) s.chosen.erase(r.index);  // 3.0.25-beta.27: by its place
    refresh();
    if (s.told++ < 40) LOG_INFO("vending: #%d -%d out of the purchase (the session's own take)", r.id, n);
    readShop(s);
    s.key.clear();
}

void press(State& s, int id) {
    const uint32_t w = buyWindow();
    if (!w) return;
    if (s.told++ < 40)
        LOG_INFO("vending: %s - the game's purchase window's 0x%X (%d things, %lld zeny)",
                 id == kBuyButton ? "«Купити»" : "«Скасувати»", unsigned(id), int(s.rows.size()), vs::total(s.rows));
    reinterpret_cast<SendMsgFn>(uintptr_t(kBuySend))(w, 0, kButtonMsg, id, 0, 0);
    s.key.clear();
}

// 3.0.24-beta.18 (items via packets, stage 4 «Лавка»; [interface] vend_packets): «Купити» - the chosen things in
// our own purchasereq (0x0134: the merchant's account, {amount, place}); off - the game's own purchase window's button
void buy(State& s, const char* by) {
    if (!(vs::total(s.rows) > 0 && vs::total(s.rows) <= s.show.zeny)) return;
    if (!g_packets) {
        press(s, kBuyButton);
        return;
    }
    const uint32_t things = thingsWindow();
    const uint32_t merchant = things ? read32(things + kShopAccount) : 0;
    const itempackets::Pairs rows = vs::picks(s.rows);  // 3.0.25-beta.27: each chosen place its own
    if (!merchant || rows.empty()) return;
    const itemactions::Result res = itemnet::vend(merchant, rows);
    if (s.told++ < 40)
        LOG_INFO("vending: %s - %zu row(s) for %lld z by the driver's own purchase (merchant %u): %s", by, rows.size(),
                 vs::total(s.rows), unsigned(merchant),
                 res == itemactions::Result::Sent ? "sent, the things awaited" : "not sent");
    if (res != itemactions::Result::Sent) {
        s.refusedHint = itemnet::lastWords();
        s.refusedAt = s.refusedHint.empty() ? 0 : GetTickCount64();
    }
    s.key.clear();
}

}  // namespace

void packet(const packets::Event& e) {
    const auto* sign = std::get_if<packets::ShopSign>(&e);
    if (!sign) return;
    State& s = state();
    if (sign->title.empty()) s.signs.erase(sign->account);
    else if (s.signs.size() < 500) s.signs[sign->account] = sign->title;
}

static void frameInner(HWND game, bool on, unsigned codePage, double k, int targetWidth,
                       int targetHeight) {
    State& s = state();
    s.codePage = codePage;
    if (on != s.on) {
        s.on = on;
        s.key.clear();
        LOG_INFO("vending: [interface] vending = %d", on ? 1 : 0);
    }
    const bool world = inGameWorld();
    if (world) hold(s, on);
    const uint32_t things = world ? thingsWindow() : 0, buy = world ? buyWindow() : 0;
    if (!on || !things || !buy || !game || k <= 0 || targetWidth <= 0 || targetHeight <= 0) {
        hide(s);
        return;
    }
    const uint32_t account = read32(things + kShopAccount);
    if (!s.shown) {
        s.show = vs::Show{};
        LOG_INFO("vending: a shop open (its merchant's account %u) - «Лавка» shows it", unsigned(account));
    }
    s.k = float(k);
    s.scale = uistyle::readingScale(k);
    s.targetW = targetWidth;
    s.targetH = targetHeight;
    s.padNow = uapad::runtime::navLook().shown;  // .210: the keys too
    readShop(s);
    if (account != s.chosenShop) seedChosen(s, account);  // 3.0.25-beta.27
    s.show.zeny = int32_t(read32(kZeny));
    if (g_packets) {  // 3.0.24-beta.18: our purchase's answer - the things came: the shop closed by its own cancel;
        itemnet::frame();  // refused or unanswered: why, in the hint's place
        const int answer = itemnet::takeVendAnswer();
        if (answer == 0) {
            press(s, kCancelButton);
        } else if (answer != -2) {
            s.refusedHint = itemnet::lastWords();
            s.refusedAt = GetTickCount64();
            s.key.clear();
        }
    }
    s.layout = vs::layout(targetWidth, targetHeight, s.scale, s.rows.size());
    s.show.scroll = std::clamp(s.show.scroll, 0, vs::mostScroll(s.layout, s.rows.size()));
    if (s.padNow && !s.rows.empty()) {
        s.show.focus = std::clamp(s.show.focus, 0, int(s.rows.size()) - 1);
        if (s.show.focus < s.show.scroll) s.show.scroll = s.show.focus;
        if (s.show.focus >= s.show.scroll + int(s.layout.lines.size()))
            s.show.scroll = s.show.focus - int(s.layout.lines.size()) + 1;
    } else if (!s.padNow) {
        s.show.focus = -1;
    }
    s.show.hoverRow = -1;
    s.show.hoverPart = 0;
    int cx = 0, cy = 0;
    if (readHoverCursor(cx, cy)) {
        const vs::Hit h = vs::hitTest(s.layout, s.show.scroll, s.rows.size(), float(cx) * float(k) - float(s.layout.x),
                                      float(cy) * float(k) - float(s.layout.y));
        s.show.hoverRow = h.row;
        s.show.hoverPart = int(h.part);
    }
    std::string key = std::to_string(account) + ';' + std::to_string(s.show.scroll) + ',' +
                      std::to_string(s.show.hoverRow) + ',' + std::to_string(s.show.hoverPart) + ',' +
                      std::to_string(s.show.focus) + ';' + std::to_string(s.show.zeny) + ';' +
                      std::to_string(s.layout.x) + ',' + std::to_string(s.layout.y) + (s.padNow ? "P" : "") + '#' +
                      std::to_string(uistyle::generation());
    for (const vs::Row& r : s.rows)
        key += ';' + std::to_string(r.id) + 'x' + std::to_string(r.stock) + '/' + std::to_string(r.chosen) +
               (r.icon ? "i" : "");
    if (const auto sign = s.signs.find(account); sign != s.signs.end()) key += '|' + sign->second;
    if (const std::string drawn = key + (uaui::ready() ? "u" : ""); drawn != s.key) {  // 3.0.18-beta.30
        s.key = drawn;
        render(s, account);
    }
    s.shown = true;
    block(s, game);
}

// 3.0.18-beta.81: the live window's model and place
static void liveFrame(State& s) {
    s.live.make("vend shop", kLive, [&](Rml::DataModelConstructor& m) {
        if (auto v = m.RegisterStruct<VendRowView>()) {
            v.RegisterMember("name", &VendRowView::name);
            v.RegisterMember("stock", &VendRowView::stock);
            v.RegisterMember("price", &VendRowView::price);
            v.RegisterMember("icon", &VendRowView::icon);
            v.RegisterMember("inside", &VendRowView::inside);
            v.RegisterMember("colour", &VendRowView::colour);
            v.RegisterMember("chosen", &VendRowView::chosen);
            v.RegisterMember("can_more", &VendRowView::canMore);
            v.RegisterMember("dear", &VendRowView::dear);
        }
        m.RegisterArray<std::vector<VendRowView>>();
        m.Bind("rows", &s.rowViews);
        m.Bind("title", &s.title);
        m.Bind("total_word", &s.totalWord);
        m.Bind("total", &s.total);
        m.Bind("zeny_word", &s.zenyWord);
        m.Bind("zeny", &s.zeny);
        m.Bind("weight_word", &s.weightWord);  // 3.0.24-beta.21
        m.Bind("weight", &s.weight);
        m.Bind("heavy", &s.heavy);
        m.Bind("buy", &s.buy);
        m.Bind("cancel", &s.cancel);
        m.Bind("hint", &s.hint);
        m.Bind("can_buy", &s.canBuy);
        m.Bind("short", &s.shortOf);
        m.Bind("hint_bad", &s.hintBad);
        m.Bind("ground", &s.ground);
        const auto many = [] { return (GetKeyState(VK_SHIFT) & 0x8000) ? kShiftMany : 1; };
        m.BindEventCallback("vs_more", [many](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& a) {
            if (!a.empty()) more(state(), a[0].Get<int>(), many());
        });
        m.BindEventCallback("vs_less", [many](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& a) {
            if (!a.empty()) less(state(), a[0].Get<int>(), many());
        });
        m.BindEventCallback("vs_card", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& a) {
            if (!a.empty()) card(state(), a[0].Get<int>(), "its name pressed");  // 3.0.18-beta.138
        });
        // 3.0.24-beta.6 (R-AR8CRT «вот лавка, не могу прочитать описание предметов»: a right press on a ware, as the
        // game's own windows take it, did nothing - the card opened on its name's left click alone): the right
        // button anywhere on a ware's line opens its card
        m.BindEventCallback("vs_press", [](Rml::DataModelHandle, Rml::Event& ev, const Rml::VariantList& a) {
            if (a.empty() || ev.GetParameter<int>("button", 0) != 1) return;
            card(state(), a[0].Get<int>(), "a right press on its line");
        });
        m.BindEventCallback("vs_buy", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
            State& st = state();
            buy(st, "a click on «Купити»");  // 3.0.24-beta.18: our own purchase with vend_packets
        });
        m.BindEventCallback("vs_cancel", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
            press(state(), kCancelButton);
        });
    });
    if (!s.live.made()) return;
    const vs::Texts t = texts(s, s.uiAccount);
    std::vector<VendRowView> rows;
    for (size_t i = 0; i < s.rows.size(); ++i) {
        const vs::Row& r = s.rows[i];
        VendRowView v;
        v.name = r.refine > 0 ? "+" + std::to_string(r.refine) + " " + r.name : r.name;
        v.inside = r.inside;
        v.colour = r.colour;
        std::string stock = t.stock;
        if (const size_t p = stock.find("{1}"); p != std::string::npos) stock.replace(p, 3, std::to_string(r.stock));
        v.stock = stock;
        v.price = vs::money(r.price) + " z";
        v.chosen = r.chosen;
        const vs::Refusal why = vs::refusal(r, vs::total(s.rows), s.show.zeny);  // 3.0.23-beta.1
        // 3.0.25-beta.27: without our packet a second place of one number refused (the game's list holds one)
        v.canMore = why == vs::Refusal::None && (g_packets || !vs::sameNumberChosen(s.rows, int(i)));
        v.dear = why == vs::Refusal::Zeny;
        if (r.icon && r.icon->width > 0) v.icon = uaui::picture(r.icon, uaui::stamp(r.icon), s.iconPrev[r.icon]);
        rows.push_back(v);
    }
    const long long sum = vs::total(s.rows);
    const Rml::String total = vs::money(sum) + " z", zeny = vs::money(s.show.zeny) + " z";
    // 3.0.24-beta.21 (the spec's «Лавка торговця»: «вес после покупки»): the character's weight with the chosen,
    // red past the most - the purchase not offered then (the server would refuse it as too heavy)
    charstatus::Status st;
    const bool weighed = readOwnStatus(st) && st.weightMost > 0;
    const bool heavy = weighed && vs::tooHeavy(s.rows, st.weight, st.weightMost);
    const Rml::String weight = weighed ? vs::money(vs::weightAfter(s.rows, st.weight)) + " / " +
                                             vs::money(st.weightMost)
                                       : "";
    const Rml::String weightWord = say(settings::Text::ShopWeightBuy);
    const bool canBuy = sum > 0 && sum <= s.show.zeny && !heavy, shortOf = sum > s.show.zeny;
    // 3.0.23-beta.1: a refused + told in the hint's place for a while
    constexpr ULONGLONG kRefusedMs = 5000;
    const bool refused = s.refusedAt && GetTickCount64() - s.refusedAt < kRefusedMs;
    vs::Texts tt = t;
    if (refused) tt.hint = s.refusedHint;
    const Rml::String ground = uisheet::Sheet::ground(0x10141C, uistyle::window(), uitheme::Group::Trade);
    const bool same = rows.size() == s.rowViews.size() &&
                      std::equal(rows.begin(), rows.end(), s.rowViews.begin(),
                                 [](const VendRowView& a, const VendRowView& b) {
                                     return a.name == b.name && a.stock == b.stock && a.price == b.price &&
                                            a.icon == b.icon && a.chosen == b.chosen && a.inside == b.inside &&
                                            a.colour == b.colour && a.canMore == b.canMore && a.dear == b.dear;
                                 });
    if (!same) s.rowViews = std::move(rows), s.live.doc.dirty("rows");
    if (t.title != s.title || t.total != s.totalWord || total != s.total || t.zeny != s.zenyWord || zeny != s.zeny ||
        t.buy != s.buy || t.cancel != s.cancel || tt.hint != s.hint || canBuy != s.canBuy || shortOf != s.shortOf ||
        ground != s.ground || refused != s.hintBad || weight != s.weight || heavy != s.heavy ||
        weightWord != s.weightWord) {
        s.title = t.title, s.totalWord = t.total, s.total = total, s.zenyWord = t.zeny, s.zeny = zeny;
        s.buy = t.buy, s.cancel = t.cancel, s.hint = tt.hint, s.canBuy = canBuy, s.shortOf = shortOf, s.ground = ground;
        s.hintBad = refused;
        s.weight = weight, s.heavy = heavy, s.weightWord = weightWord;  // 3.0.24-beta.21
        s.live.doc.dirtyAll();
    }
    s.live.frame(s.shown, s.layout.x, s.layout.y, int(winstack::Win::Vending), ".pm, .btn, .x");
}

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    frameInner(game, on, codePage, k, targetWidth, targetHeight);
    State& s = state();
    liveFrame(s);  // the old edition (the sheet) gone: the live window alone
}

void draw(FrameRecord& record, gpu::Renderer& renderer) {
    State& s = state();
    if (!s.live.shown) return;  // 3.0.18-beta.81
    s.live.draw(s.shadow, record, renderer, s.scale, s.k);
}

bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
    State& s = state();
    if (s.live.shown) {  // 3.0.18-beta.81: RmlUi's
        if (!s.live.mouse(game, m, wp, lp)) return false;
        result = 0;
        return true;
    }
    return false;  // the old edition gone: the live window alone
}

bool shown() { return state().shown; }

void setPackets(bool on) {
    if (on != g_packets)
        LOG_INFO("vending: %s", on ? "items via packets - the purchase sent by the driver itself ([interface] "
                                     "vend_packets)"
                                   : "the game's own purchase (its window's «Купити»)");
    g_packets = on;
}

bool close() {
    State& s = state();
    if (!s.shown) return false;
    press(s, kCancelButton);
    return true;
}

void beforeGameDraw() {
    State& s = state();
    if (s.on && inGameWorld()) hold(s, true);
}

void padCommand(PadCommand c) {
    State& s = state();
    if (!s.shown) return;
    const int n = int(s.rows.size());
    switch (c) {
        case PadCommand::Up: s.show.focus = std::max(0, s.show.focus - 1); break;
        case PadCommand::Down: s.show.focus = std::min(std::max(0, n - 1), s.show.focus + 1); break;
        case PadCommand::More: more(s, s.show.focus, 1); break;
        case PadCommand::Less: less(s, s.show.focus, 1); break;
        case PadCommand::Buy:
            buy(s, "the controller's Buy");
            break;
        case PadCommand::Cancel: press(s, kCancelButton); break;
        case PadCommand::Card: card(s, s.show.focus, "the controller's Y"); break;
    }
    s.key.clear();
}

bool box(int& x, int& y, int& w, int& h) {
    const State& s = state();
    if (!s.shown) return false;
    if (s.live.box(x, y, w, h)) return true;  // 3.0.18-beta.81
    x = s.layout.x;
    y = s.layout.y;
    w = s.layout.w;
    h = s.layout.h;
    return true;
}

}  // namespace uagfx::win::vendshopwin
