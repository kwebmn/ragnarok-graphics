#include "win/shop_window.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "core/char_status.hpp"
#include "core/hash64.hpp"
#include "core/item_info.hpp"
#include "core/item_packets.hpp"
#include "core/layout.hpp"
#include "core/pad_glyphs.hpp"
#include "core/reference_index.hpp"
#include "core/settings/strings.hpp"
#include "core/shop_guard.hpp"
#include "core/shop_window.hpp"
#include "core/ui_icons.hpp"
#include "core/ui_style.hpp"
#include "core/ui_theme.hpp"
#include "core/window_drag.hpp"
#include "pad/win/runtime.hpp"
#include "win/chat_window.hpp"
#include "win/client_tables.hpp"
#include "win/game_camera.hpp"
#include "win/game_item.hpp"
#include "win/game_memory.hpp"
#include "win/game_mode.hpp"
#include "win/game_wnd.hpp"
#include "win/held_button.hpp"
#include "win/info_card.hpp"
#include "win/item_net.hpp"
#include "win/item_window.hpp"
#include "win/log.hpp"
#include "win/placed_part.hpp"
#include "win/real_ddraw.hpp"
#include "win/reference_load.hpp"
#include "win/ui_field.hpp"
#include "win/window_stack.hpp"
#include "win/words.hpp"
#include "uikit/shop_live.hpp"

namespace uagfx::win::shopwin {
namespace {

namespace sw = uagfx::shopwin;
namespace sl = uikit::shop;
using settings::Text;
using sw::Part;
using sw::Tab;

// uaRO.exe's windows of a deal: its choice (UI window 0x19), the shop's list (0x16), the cart of the bought (0x17) and
// of the sold (0x18), and the bar of the pointed thing's points (0x32) the first of the carts brings - deleted by a
// change of the map alone
constexpr gamewnd::Known kChoice{gamewnd::kManager + 0xF8, 0x699410, 0x47E430};
constexpr gamewnd::Known kList{gamewnd::kManager + 0xEC, 0x69B3E0};
constexpr gamewnd::Known kBought{gamewnd::kManager + 0xF0, 0x69B5A8, 0x4B35D0};
constexpr gamewnd::Known kSold{gamewnd::kManager + 0xF4, 0x69B6D8, 0x4B6B70};
constexpr gamewnd::Known kBar{gamewnd::kManager + 0xD0, 0x6988C8};
constexpr uint32_t kNpc = 0x60;         // the choice's: whose it is
constexpr uint32_t kPlayersCart = 0xA0;  // the bought's: not 0 - of another player's shop, not of an NPC's
constexpr int kToSell = 0x9D, kToBuy = 0x9E;  // their buttons
// The game mode's messages: the sale's or the purchase's list asked of the NPC (the packet 0x00c5)
constexpr int kAskSell = 0x28, kAskBuy = 0x29;
// 3.0.25-beta.2 (R-GX33QA: «персонаж не може двигатись» after a purchase): the deal's end, as the game's own cart ends
// it after its OK and its cancel - the deal's windows deleted and the mode's «talking to an NPC» (+0x278, set by the
// deal's choice) cleared. While that is set no click on the ground is a walk (0x566E2A), and the server's answers leave
// it set
constexpr int kDealEnd = 0x2B;

constexpr ULONGLONG kReadMs = 200, kWaitMs = 3000;
constexpr size_t kMostTyped = 72;  // bytes of UTF-8
constexpr int kFar = 100000;       // more rows than any list has
constexpr int kCardGap = 8;        // the game's pixels

constexpr PlacedWindow::Kept kKept{"shop", layout::kShopState, {0.5f, 0.3f}, uistyle::readingScale};

sw::Texts words() {
    sw::Texts t;
    t.title = say(Text::ShopTitle), t.buy = say(Text::ShopBuy), t.sell = say(Text::ShopSell);
    t.search = say(Text::ShopSearch), t.ware = say(Text::ShopWare), t.price = say(Text::ShopPrice);
    t.weight = say(Text::ShopWeight), t.cart = say(Text::ShopCart), t.amount = say(Text::ShopAmount);
    t.sum = say(Text::ShopSum), t.total = say(Text::ShopTotal);
    t.left = say(Text::ShopLeft), t.after = say(Text::ShopAfter);
    t.weightBuy = say(Text::ShopWeightBuy), t.weightSell = say(Text::ShopWeightSell);
    t.clear = say(Text::ShopClear), t.etc = say(Text::ShopSellEtc), t.note = say(Text::ShopNote);
    t.empty = say(Text::ShopEmpty), t.waiting = say(Text::ShopWaiting);
    t.notFound = say(Text::SearchNothing), t.nothingToSell = say(Text::ShopNothingToSell);
    t.choose = say(Text::ShopChoose), t.toCart = say(Text::ShopToCart);
    t.plus = "+1", t.minus = "\xE2\x88\x92" "1";
    t.typeAmount = say(Text::ShopKeyAmount), t.remove = say(Text::ShopRemove), t.info = say(Text::ShopInfo);
    t.close = say(Text::SkillsPadClose), t.space = say(Text::ShopSpace);
    t.click = say(Text::KeyClick), t.all = say(Text::KeyHintPickAll);
    t.editHint = say(Text::ShopEditHint);
    return t;
}

struct Deal {  // the game's windows of it now, 0 where there is none
    uint32_t choice = 0, list = 0, bought = 0, sold = 0;
    bool buying() const { return list && bought; }
    bool selling() const { return list && sold; }
    uint32_t cart() const { return bought ? bought : sold; }
};
Deal dealNow() {
    Deal d{kChoice.now(), kList.now(), kBought.now(), kSold.now()};
    if (d.bought && read32(d.bought + kPlayersCart)) d.bought = 0;
    return d;
}

struct Window final : PlacedPart<sl::Model, sw::Layout, sl::rml, sl::bind, sl::refit> {
    Window() : PlacedPart(winstack::Win::Shop, kKept) {}

    sw::Data data;
    sw::Show show;

    void frame(HWND wnd, bool now, unsigned page, double pixels, int w, int h) {
        itemnet::frame();  // shown or not: the deal ends as it is sent, its answer comes with the shop gone
        codePage_ = page;
        turn(now, "shop: [interface] shop");
        const Deal deal = inGameWorld() ? dealNow() : Deal{};
        if (inGameWorld()) hold(deal);
        const bool here = deal.buying() || deal.selling();
        const bool waits = !here && (deal.choice || GetTickCount64() < waitUntil_);
        if (!here && !waits) over();
        const bool up = open(on && (here || waits), wnd, pixels, w, h);
        giveUpLost(bar_);
        if (!up) return closed();
        if (fresh) show.framed = show.cartFocus = false, show.ware = show.line = 0;
        read(deal);
        if (fresh && tell())
            LOG_INFO("shop: the shop's window open - %s, %zu ware(s), the NPC %u%s%s",
                     data.waiting ? "waiting for its list" : data.tab == Tab::Buy ? "buying" : "selling",
                     data.wares.size(), npc_, data.name.empty() ? "" : " - ", data.name.c_str());
        look();
        give(Key64().all(sw::keyOf(data), sw::keyOf(show)).value(), [this](sl::Model& m) {
            m.searchIcon = searchIcon();
            sl::fill(m, data, show, words(), scale, live.pictures(show.sony));
        });
    }

    void beforeDraw() {
        if (!on || !inGameWorld()) return;
        const Deal deal = dealNow();
        hold(deal);
        if (std::exchange(choice_, deal.choice) != deal.choice && deal.choice) choose(deal.choice);
    }

    // ---- the game's own deal ----

    // Its windows out of sight while ours is in their place
    void hold(const Deal& deal) {
        const bool ours = on && (deal.choice || deal.buying() || deal.selling());
        const uint32_t windows[] = {deal.choice, deal.list, deal.bought, deal.sold};
        for (size_t i = 0; i < std::size(windows); ++i) hidden_[i].hold(windows[i], ours, nullptr);
        // 3.0.11-beta.195 (the tester: «менюшка ... яка вилазить - у старому стилі»): the bar too, but with another
        // player's shop
        barHidden_.hold(kBar.now(), on && (deal.bought || !kBought.now()), "shop: the game's bar of a thing's points");
    }

    // The NPC asks whether to buy or to sell: answered at once, the list comes as the tab of ours
    void choose(uint32_t choice) {
        npc_ = read32(choice + kNpc);
        const auto known = names_.find(npc_);
        data.name = known != names_.end() ? known->second : std::string();  // not the one's before
        gamewnd::press(choice, want_ == Tab::Sell ? kToSell : kToBuy);
        data.tab = want_;
        await(true);
        if (tell())
            LOG_INFO("shop: the deal's choice of the NPC %u - its own %s pressed", npc_,
                     want_ == Tab::Sell ? "«Продати»" : "«Купити»");
    }

    void await(bool asked) {
        data.waiting = asked;
        waitUntil_ = asked ? GetTickCount64() + kWaitMs : 0;
    }

    void over() {
        want_ = Tab::Buy;
        list({});
        show.search = {};
    }

    void closed() {
        show.typing = false;
        bar_ = {};
        hide();
    }

    void close(const char* by) {
        const Deal deal = dealNow();
        const uint32_t its = deal.cart() ? deal.cart() : deal.choice;
        gamewnd::press(its, gamewnd::kCancel);
        await(false);
        if (tell()) LOG_INFO("shop: %s - %s", by, its ? "the deal closed by its own cancel" : "no deal to close");
    }

    // 3.0.11-beta.100: the other tab - the deal cancelled, the other list asked of the same NPC
    void toTab(Tab want, const char* by) {
        if (want == data.tab && !data.waiting) return;
        if (!npc_) {
            if (tell()) LOG_INFO("shop: %s - the other tab needs the NPC, not known", by);
            return;
        }
        gamewnd::press(dealNow().cart(), gamewnd::kCancel);
        const bool asked = gamemode::tell(want == Tab::Sell ? kAskSell : kAskBuy, int(npc_));
        want_ = data.tab = want;
        await(asked);
        list({});
        show.search = {}, show.typing = false;
        if (tell())
            LOG_INFO("shop: %s - %s %s", by, want == Tab::Sell ? "«Продати»" : "«Купити»",
                     asked ? "asked of the NPC" : "not asked");
    }

    // The cart by our own packet, its answer awaited (win/item_net)
    void confirm(const char* by) {
        sw::endEdit(data, show.edit);
        const bool buy = data.tab == Tab::Buy;
        const Deal deal = dealNow();
        const bool ready = !data.waiting && (buy ? deal.buying() : deal.selling());
        if (ready) readWares();  // as the game keeps them at this very moment: another list empties the cart
        const sw::Sums sum = sw::sums(data);
        if (!ready || !sum.ok) {  // 3.0.18-beta.136 (R-GSUTKG): why nothing was sent, told
            if (tell())
                LOG_INFO("shop: %s - nothing sent: %s", by,
                         !ready ? "no list of the game's" : "the cart empty, or past the money or the weight");
            return;
        }
        itempackets::Pairs rows;
        for (const sw::Line& l : data.cart) {
            const sw::Ware& w = data.wares[size_t(l.ware)];
            if (l.amount > 0) rows.push_back({uint16_t(buy ? w.id : w.place), uint16_t(l.amount)});
        }
        const bool sent = itemnet::deal(buy, rows) == itemactions::Result::Sent;
        const bool ended = sent && gamemode::tell(kDealEnd);
        LOG_INFO("shop: %s - %zu row(s) %s for %lld z by our own packet: %s", by, rows.size(),
                 buy ? "to buy" : "to sell", sum.total,
                 !sent   ? "not sent"
                 : ended ? "sent, the deal ended as the game's own OK ends it"
                         : "sent, the deal NOT ended (no game mode)");
        if (sent) emptyCart();
    }

    // ---- what it shows ----

    void read(const Deal& deal) {
        charstatus::Status own;
        if (readOwnStatus(own)) data.zeny = own.zeny, data.weight = own.weight, data.weightMost = own.weightMost;
        data.place = readGameMap();
        if (!deal.buying() && !deal.selling()) {
            data.waiting = true;
            return list({});
        }
        const Tab tab = deal.buying() ? Tab::Buy : Tab::Sell;
        const int page = int(codePage_) * 8 + int(language());
        const ULONGLONG now = GetTickCount64();
        const bool another = tab != data.tab || data.waiting || scale != readScale_ || page != readPage_;
        if (!fresh && !another && now - readAt_ < kReadMs) return;
        readAt_ = now, readScale_ = scale, readPage_ = page;
        data.tab = tab;
        await(false);
        readWares();
        data.name = npcName();
    }

    // The deal's list as the game keeps it, each price after Discount or Overcharge. Of what may be sold: not what is
    // worn - the arrows by their place - nor starred (core/shop_guard)
    void readWares() {
        const bool sale = data.tab == Tab::Sell;
        const auto refs = reference::index();
        const uint32_t arrows = gameitem::arrowsNow();
        std::vector<sw::Ware> now;
        for (gameitem::Thing& t : gameitem::list(gameitem::kDealList)) {
            if (!t.id) continue;
            iteminfo::wearArrows(t, arrows);
            if (sale && !shopguard::sellable(itemswin::starredIds().count(t.id) > 0, t.worn != 0)) continue;
            sw::Ware w;
            w.id = t.id, w.place = t.index, w.type = t.type;
            w.price = t.price;
            if (sale) w.count = t.count, w.refine = t.refine, w.cards = shopguard::cardsIn(t.cards);
            w.identified = t.identified;
            w.name = gameitem::name(t, codePage_);
            w.icon = clienttables::itemIcon(t.id, sw::iconSide(scale), 4 * scale);
            if (refs)
                if (const auto known = refs->items.find(t.id); known != refs->items.end())
                    w.weight = known->second.weight;
            now.push_back(std::move(w));
        }
        list(std::move(now));
    }

    void list(std::vector<sw::Ware> now) {  // another one empties the cart: its rows are places in it
        if (!sw::sameWares(data.wares, now)) {
            emptyCart();
            show.scroll = show.ware = 0;
            guard_ = {}, askedTill_ = 0;
        }
        data.wares = std::move(now);
    }

    void emptyCart() {
        data.cart.clear();
        show.edit = {};
        show.line = show.cartScroll = 0;
        show.cartFocus = false;
    }

    // The reference's shop with these very wares on this map; a sale's list tells nothing: the nearest
    std::string npcName() {
        if (const auto known = names_.find(npc_); known != names_.end()) return known->second;
        const auto refs = reference::index();
        int x = 0, y = 0, mapW = 0, mapH = 0;
        if (!refs || !readPlayerCell(x, y, mapW, mapH)) return {};
        std::vector<int> ids;
        if (data.tab == Tab::Buy)
            for (const sw::Ware& w : data.wares) ids.push_back(w.id);
        const int at = sw::matchShop(refs->shops, data.place, ids, x, y);
        if (at < 0) return {};
        const std::string name = refs->shops[size_t(at)].name;
        if (!ids.empty() && npc_) names_[npc_] = name;  // kept for its sale
        return name;
    }

    std::string searchIcon() {
        const int side = std::max(8, int(std::lround(15 * scale)));
        const uint32_t ink = uaui::themed(0x9AA3B5, uitheme::Group::Trade);
        return live.made("search" + std::to_string(side) + ':' + std::to_string(ink), side, side,
                         [&](panel::Picture& p) {
                             uiicons::draw(p, uiicons::Icon::Search, 0, 0, float(side), ink, 0.9f, 2.2f);
                         });
    }

    void look() {
        const ULONGLONG now = GetTickCount64();
        const uapad::runtime::Look pad = uapad::runtime::navLook();
        show.pad = pad.shown, show.sony = pad.sony, show.keys = padglyph::keyCaps();
        show.rows = windowstack::rowsOf(win);  // 3.0.24-beta.52: its corner's, a row a step
        windowstack::setCellStep(win, sw::rowStep(scale));
        show.caretOn = (show.typing || typed()) && now / 530 % 2 == 0;
        show.said = now < askedTill_ ? asked_ : itemnet::lastWords();
        sw::follow(data, show);
        float x = 0, y = 0;  // under the controller its own place is lit alone
        show.over = bar_.index >= 0                 ? sw::Hit{Part(bar_.index), -1}
                    : !pad.shown && pointed(x, y) ? panel::hitAt(layout, x, y, sw::kGround)
                                                  : sw::Hit{};
    }

    bool typed() const { return show.edit.ware >= 0; }  // an amount is being

    // ---- the cart ----

    void putIn(int ware, int by) {
        if (ware < 0) return;
        sw::endEdit(data, show.edit);
        if (by > 0 && asks(ware)) return;
        sw::put(data, ware, by);
        sw::showLine(data, show, ware);
    }

    // 3.0.24-beta.21 (the spec: a card - always asked, +5 and over - asked): such a thing goes into the sale by the
    // second press within kConfirmMs; the first tells why, in the note's place
    bool asks(int ware) {
        if (data.tab != Tab::Sell || sw::lineOf(data.cart, ware) >= 0) return false;
        const sw::Ware& w = data.wares[size_t(ware)];
        const shopguard::Ask why = shopguard::askBeforeSelling(w.refine, w.cards);
        const ULONGLONG now = GetTickCount64();
        askedTill_ = 0;
        if (guard_.pass(ware, why, uint32_t(now))) return false;
        const bool card = why == shopguard::Ask::Card;
        asked_ = settings::fmt(say(card ? Text::ShopSellAskCard : Text::ShopSellAskRefine),
                               {w.name, std::to_string(w.refine)});
        askedTill_ = now + shopguard::kConfirmMs;
        if (tell()) LOG_INFO("shop: #%d asked before selling (%s)", w.id, card ? "a card" : "refined");
        return true;
    }

    void takeOut(int ware, const char* by) {
        const int amount = ware < 0 ? 0 : sw::amountOf(data.cart, ware);
        if (show.edit.ware == ware) show.edit = {};
        sw::takeBack(data, ware);
        if (amount > 0 && tell())
            LOG_INFO("shop: %s - %d of #%d taken back out of the cart", by, amount, data.wares[size_t(ware)].id);
    }

    void typeDigit(int ware, int digit) {
        if (show.edit.ware != ware && asks(ware)) return;
        show.framed = true;
        sw::typeDigit(data, show.edit, ware, char('0' + digit));
        sw::showLine(data, show, ware);
    }

    static bool cardUp() { return infocardwin::itemOpen() != 0; }

    // 3.0.11-beta.101 (the owner: «и чтобы описание вещи можно было посмотреть»): the game's own card of the ware, as
    // its shop shows one, beside ours; asked of the same thing again - closed
    void card(int ware, const char* by) {
        if (ware < 0) return;
        const sw::Ware& w = data.wares[size_t(ware)];
        const std::pair<int, int> its{w.id, w.place};
        if (cardUp() && cardOf_ == its) return infocardwin::close(infocardwin::Kind::Item);
        uint32_t info = 0;  // where the game keeps it now
        for (const gameitem::Thing& t : gameitem::list(gameitem::kDealList))
            if (!info && t.id == w.id && t.index == w.place) info = t.at;
        if (!infocardwin::showItem(info)) return;
        cardOf_ = its;
        const uint32_t own = infocardwin::itemOpen();
        const gamewnd::Rect r = gamewnd::rectOf(own);
        const auto game = [this](int target) { return int(float(target) / k); };
        int x = game(layout.x + layout.w) + kCardGap;
        if (x + r.w > game(targetW)) x = game(layout.x) - kCardGap - r.w;
        if (x < 0) x = std::max(0, game(targetW) - r.w);
        gamewnd::move(own, x, std::clamp(game(layout.y), 0, std::max(0, game(targetH) - r.h)));
        if (tell()) LOG_INFO("shop: %s - the card of #%d", by, w.id);
    }

    // ---- the mouse ----

    bool mouse(HWND wnd, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
        float x = 0, y = 0;
        if (!at(wnd, m, lp, x, y)) return false;
        if (dragged(m, x, y)) return result = 0, true;
        const bool moved = m == WM_MOUSEMOVE, left = m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK;
        if (bar_.index >= 0 && (moved || m == WM_LBUTTONUP)) {
            scrolled(y);
            if (!moved) bar_ = {};
            return result = 0, true;
        }
        const sw::Hit hit = panel::hitAt(layout, x - float(layout.x), y - float(layout.y), sw::kGround);
        if (hit.part == Part::None) {  // the world's, or another window's: nothing is typed here any longer
            if (left || m == WM_RBUTTONDOWN) show.typing = false, sw::endEdit(data, show.edit);
            return false;
        }
        if (moved) return false;
        if (m == WM_MOUSEWHEEL) sw::wheel(data, show, hit.part, GET_WHEEL_DELTA_WPARAM(wp) > 0);
        if (m == WM_RBUTTONDOWN && (hit.part == Part::Ware || sw::ofCart(hit.part))) card(hit.index, "a right click");
        if (left) press(hit, GET_KEYSTATE_WPARAM(wp), x, y);
        return result = 0, true;
    }

    void press(const sw::Hit& hit, WORD keys, float x, float y) {
        const bool shift = (keys & MK_SHIFT) != 0, ctrl = (keys & MK_CONTROL) != 0;
        const int ware = hit.part == Part::Ware ? hit.index : -1;
        const bool twice = clicks_.twice(ware, GetTickCount64(), GetDoubleClickTime());
        if (hit.part != Part::Search) show.typing = false;
        if (hit.part != Part::Amount) sw::endEdit(data, show.edit);
        switch (hit.part) {
            case Part::Close: return close("its close");
            case Part::Title: return grab(x, y);
            case Part::Tab: return toTab(hit.index == 1 ? Tab::Sell : Tab::Buy, "a click on its tab");
            case Part::Search: show.typing = true, show.search.all = false; return;
            case Part::Ware:
                sw::frameOn(data, show, ware, false);
                return putIn(ware, sw::clickBy(data.tab, shift, ctrl, twice));
            case Part::Line: return sw::frameOn(data, show, hit.index, true);
            case Part::Less: return putIn(hit.index, shift ? -10 : -1);
            case Part::More: return putIn(hit.index, shift ? 10 : 1);
            case Part::Amount:  // the digits replace it
                sw::frameOn(data, show, hit.index, true);
                return sw::beginEdit(data, show.edit, hit.index);
            case Part::TakeBack: return takeOut(hit.index, "its cross");
            case Part::Confirm: return confirm("a click on its button");
            case Part::Clear: return emptyCart();
            case Part::Etc: {
                const int rows = sw::putMisc(data);
                if (tell()) LOG_INFO("shop: «Усе з «Різне»» - %d row(s) into the sale", rows);
                return;
            }
            case Part::ListBar:
            case Part::CartBar: windrag::pressed(bar_, int(hit.part), x, y); return scrolled(y);
            case Part::List:
            case Part::Cart:
            case Part::Body:
            case Part::None: return;
        }
    }

    void scrolled(float y) {  // the bar's thumb to the pointer, till the button comes up
        const Part part = Part(bar_.index);
        const panel::Box track = panel::spotOf(layout, sw::Hit{part, -1});
        if (track.h > 0) sw::barTo(data, show, part == Part::CartBar, (y - float(layout.y) - track.y) / track.h);
    }

    // ---- the keys ----

    bool key(UINT m, WPARAM wp) {
        if (show.typing && !(m == WM_KEYDOWN && (wp == VK_DOWN || wp == VK_TAB))) {
            uifield::Result result = uifield::Result::None;
            const bool taken = uifield::key(show.search, m, wp, kMostTyped, result);
            if (result == uifield::Result::Changed) show.scroll = show.ware = 0;
            if (result == uifield::Result::Done) show.typing = false;
            return taken;
        }
        if (m != WM_KEYDOWN || GetKeyState(VK_MENU) < 0) return false;
        if (std::exchange(show.typing, false)) {  // from the search into the list
            show.framed = true, show.cartFocus = false, show.ware = 0;
            sw::showFrame(data, show);
            return true;
        }
        if (!typed() && !chatwin::inputEmpty()) return false;  // words in the chat's line: its keys
        const bool shift = GetKeyState(VK_SHIFT) < 0, ctrl = GetKeyState(VK_CONTROL) < 0;
        const int framed = typed() ? show.edit.ware : sw::framedWare(data, show);
        if (const int digit = digitOf(wp, shift); digit >= 0 && !ctrl) {
            if (framed >= 0) typeDigit(framed, digit);
            return framed >= 0;
        }
        const int page = show.cartFocus ? sw::cartRows(show) : show.rows;
        switch (wp) {
            case VK_BACK:
                if (!typed()) return false;
                sw::eraseDigit(data, show.edit);
                return true;
            case VK_RETURN:
                if (typed()) return sw::endEdit(data, show.edit), true;
                if (data.cart.empty()) return false;  // the chat's
                return confirm("Enter"), true;
            case VK_ESCAPE:
                if (!typed() && chatwin::escForLine()) return false;
                return back("Esc"), true;
            case VK_UP: return step(-1), true;
            case VK_DOWN: return step(1), true;
            case VK_PRIOR: return step(-page), true;
            case VK_NEXT: return step(page), true;
            case VK_HOME: return step(-kFar), true;
            case VK_END: return step(kFar), true;
            case VK_LEFT: return cross(false), true;
            case VK_RIGHT: return cross(true), true;
            case VK_TAB: return cross(!show.cartFocus), true;
            case VK_SPACE: return more(framed, shift ? 10 : 1);
            case VK_ADD:
            case VK_OEM_PLUS: return more(framed, 1);
            case VK_SUBTRACT:
            case VK_OEM_MINUS: return more(framed, -1);
            case VK_DELETE: return takeOut(framed, "Del"), true;
            case VK_F1: return card(framed, "F1"), true;
            default: return false;
        }
    }

    static int digitOf(WPARAM key, bool shift) {
        if (key >= '0' && key <= '9' && !shift) return int(key - '0');
        return key >= VK_NUMPAD0 && key <= VK_NUMPAD9 ? int(key - VK_NUMPAD0) : -1;
    }

    void step(int by) {
        sw::endEdit(data, show.edit);
        sw::moveFrame(data, show, by);
    }

    void cross(bool toCart) {
        sw::endEdit(data, show.edit);
        sw::switchPane(data, show, toCart);
    }

    bool more(int ware, int by) {
        if (ware < 0) return false;
        show.framed = true;
        putIn(ware, by);
        return true;
    }

    void back(const char* by) {  // the typing as it was, else the card, else the deal
        if (typed()) sw::cancelEdit(data, show.edit);
        else if (cardUp()) infocardwin::close(infocardwin::Kind::Item);
        else close(by);
    }

    // ---- the controller ----

    void pad(PadCommand c, int times) {
        show.framed = true;
        const int ware = sw::framedWare(data, show);
        switch (c) {
            case PadCommand::Up: return step(-1);
            case PadCommand::Down: return step(1);
            case PadCommand::Left: return cross(false);
            case PadCommand::Right: return cross(true);
            case PadCommand::Plus: return putIn(ware, std::max(1, times));
            case PadCommand::Minus: return putIn(ware, -std::max(1, times));
            case PadCommand::TakeBack: return takeOut(ware, "the controller's LT");
            case PadCommand::Info: return card(ware, "the controller's Y");
            case PadCommand::Confirm: return confirm("the controller's Start");
            case PadCommand::TabBack:
            case PadCommand::TabOn:
                return toTab(data.tab == Tab::Buy ? Tab::Sell : Tab::Buy, "the controller's LB / RB");
            case PadCommand::Close:
                if (std::exchange(show.typing, false)) return;
                return back("the controller's B");
        }
    }

private:
    unsigned codePage_ = 0;
    ULONGLONG readAt_ = 0;
    float readScale_ = 0;
    int readPage_ = 0;
    gamewnd::Hidden hidden_[4], barHidden_;
    uint32_t choice_ = 0, npc_ = 0;  // the choice answered last; whose shop it is
    std::map<uint32_t, std::string> names_;  // the NPCs' found by their wares
    Tab want_ = Tab::Buy;                    // what the next choice is answered
    ULONGLONG waitUntil_ = 0;
    shopguard::Confirm guard_;
    std::string asked_;
    ULONGLONG askedTill_ = 0;
    sw::Clicks clicks_;
    windrag::Press bar_;  // a scroll bar held: its Part
    std::pair<int, int> cardOf_{-1, -1};  // the thing whose card was asked for last: its number, its place
};

Window& state() {
    static Window s;
    return s;
}

}  // namespace

PlacedWindow& window() { return state(); }

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    state().frame(game, on, codePage, k, targetWidth, targetHeight);
}

bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) { return state().mouse(game, m, wp, lp, result); }

bool key(UINT m, WPARAM wp, LPARAM) { return state().shown && state().key(m, wp); }

void beforeGameDraw() { state().beforeDraw(); }

void padCommand(PadCommand c, int times) {
    if (state().shown) state().pad(c, times);
}

}  // namespace uagfx::win::shopwin
