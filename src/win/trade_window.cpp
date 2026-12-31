#include "win/trade_window.hpp"

#include <cstdint>
#include <string>

#include "core/bytes.hpp"
#include "core/hash64.hpp"
#include "core/hover_tip.hpp"
#include "core/item_packets.hpp"
#include "core/item_window.hpp"
#include "core/layout.hpp"
#include "core/settings/strings.hpp"
#include "core/trade_window.hpp"
#include "core/ui_style.hpp"
#include "core/window_drag.hpp"
#include "pad/core/config/bindings.hpp"
#include "pad/win/runtime.hpp"
#include "win/client_tables.hpp"
#include "win/code_page.hpp"
#include "win/game_item.hpp"
#include "win/game_memory.hpp"
#include "win/game_mode.hpp"
#include "win/game_wnd.hpp"
#include "win/info_card.hpp"
#include "win/item_net.hpp"
#include "win/item_window.hpp"
#include "win/log.hpp"
#include "win/placed_part.hpp"
#include "win/window_stack.hpp"
#include "win/words.hpp"
#include "uikit/trade_live.hpp"

namespace uagfx::win::tradewin {
namespace {

namespace tw = uagfx::tradewin;
namespace tl = uikit::trade;
using settings::Text;
using tw::Part;

// uaRO.exe's trade window (UI window 0x1F, made at the trade's start - 0x00e7 result 3 - and deleted at its end): its
// drop takes a bag thing's drag, asks how many of a stack, refuses once locked; its zeny field (+0x6C); the partner's
// name (an std::string: c_str +0xA0, length +0xA4); the locks (+0x70 yours by the server, +0x74 the partner's, +0x78
// your «OK» pressed, +0x7C «Trade» pressed)
constexpr gamewnd::Known kTrade{gamewnd::kManager + 0x10C, 0x699A98, 0x4840C0, 0x4848A0};
constexpr uint32_t kZenyEdit = 0x6C, kMineLocked = 0x70, kTheirsLocked = 0x74, kOkPressed = 0x78, kTraded = 0x7C;
constexpr uint32_t kNameAt = 0xA0, kNameLength = 0xA4;
// The session's trade: your ten ITEM_INFOs (a slot empty with its count 0) and the partner's, the zeny offered by each;
// your zeny. The game mode's message 0x11 - a bag thing's drag begun, as «Речі»'s press - and its drag (the kind first)
constexpr uint32_t kSession = 0x771148, kMine = kSession + 0x1290, kTheirs = kSession + 0x1560;
constexpr uint32_t kMineZeny = kSession + 0x1830, kTheirZeny = kSession + 0x1834, kZenyNow = 0x772038;
constexpr int kBagDragMsg = 0x11, kBagDrag = 1;
constexpr uint32_t kDragInfo = 0x32C;
// How many of what it offered last (the mode's message 0x38: a thing's, the zeny's) - at the server's 0x00ea with the
// place 0 the game adds it to your zeny offered and takes it from your zeny shown (uaRO.exe 0x586CF6)
constexpr uint32_t kOfferedLast = 0x10C;
constexpr int kTakeKeysMsg = 0x36;  // the game's chat: its line the keys' again

constexpr ULONGLONG kReadMs = 200, kBlinkMs = 530, kRefusedMs = 6000;
constexpr size_t kMostDigits = 10;
enum Button { Ready, Trade, Cancel };  // as core/trade_window has them

constexpr PlacedWindow::Kept kKept{"trade", layout::kTradeState, {0.30f, 0.25f}, uistyle::readingScale};

struct Window final : PlacedPart<tl::Model, tw::Layout, tl::rml, tl::bind, tl::refit> {
    Window() : PlacedPart(winstack::Win::Trade, kKept) {}

    gamewnd::Behind game{kTrade, "trade: the game's trade window"};
    unsigned codePage = 0;
    tw::Side me, them, themBefore;
    tw::Changed changed;    // 3.0.24-beta.24: when each of the partner's slots and their zeny last changed
    bool wasReady = false;  // ... your «Готово» seen on the last read
    std::string partner;
    long long zenyNow = 0;
    tw::ZenyOffer zeny;        // yours, offered by our own packets
    ULONGLONG refusedAt = 0;  // ... the last sum the server did not take
    ULONGLONG readAt = 0;
    tw::Show show;
    HoverTip tip;  // the cell pointed at - its tip
    bool bagAsked = false;  // just begun: «Речі» beside it, made before the game draws its windows
    int padFocus = 0;
    bool padNow = false;

    void frame(HWND wnd, bool now, unsigned page, double pixels, int w, int h) {
        codePage = page;
        turn(now, "trade: [interface] trade");
        const uint32_t window = game.hold(on);
        if (!open(on && window, wnd, pixels, w, h)) {
            show.typing = bagAsked = false;
            return hide();
        }
        const ULONGLONG t = GetTickCount64();
        if (fresh) begun(window);
        if (fresh || t - readAt >= kReadMs) {
            readAt = t;
            read(window);
        }
        if (fresh) LOG_INFO("trade: a trade with %s begun - «Обмін» shows it", partner.c_str());
        lay(0, [this] { return tw::layout(0, 0, scale); });
        look(t);
        const tw::Texts said = words();
        const uint64_t key = Key64().all(tw::keyOf(me), tw::keyOf(them), tw::keyOf(show), tw::keyOf(said)).value();
        give(key, [&](tl::Model& m) {
            tl::fill(m, me, them, show, said, made.s, [this](const panel::Picture* p) { return live.icon(p); });
        });
        if (!live.shown() || !live.model.tip) return;  // beside the pointed cell, by the tip's own size
        const float tipX = live.model.tipX, tipY = live.model.tipY;
        tl::placeTip(live.doc.doc(), live.model, layout, show.hover);
        if (tipX != live.model.tipX || tipY != live.model.tipY) live.doc.dirty("tipX"), live.doc.dirty("tipY");
    }

    void begun(uint32_t window) {  // the partner's changes watched anew
        keysToChat(window);
        bagAsked = true;
        changed = tw::Changed{};
        wasReady = false;
        themBefore = tw::Side{};
        partner.clear();
        show = tw::Show{};
        padFocus = 0;
    }

    // The game gives its own zeny field, unseen under ours, the keys at the start (uaRO.exe 0x4835FE; R-U5M8GQ): back
    // to the chat's line, as the game itself does when the field goes
    void keysToChat(uint32_t window) {
        const uint32_t edit = read32(window + kZenyEdit);
        if (!edit || gamewnd::focused() != edit) return;
        gamewnd::unfocus();
        gamewnd::tell(gamewnd::kChat.now(), kTakeKeysMsg);
        if (tell()) LOG_INFO("trade: the keys taken from the game's own zeny field, back to the chat");
    }

    // What is pointed at, by the mouse or the controller
    void look(ULONGLONG t) {
        float x = 0, y = 0;
        const tw::Hit hit = pointed(x, y) ? tw::hitTest(layout, x, y) : tw::Hit{};
        show.hover = hit.part == Part::Cell ? hit.index : -1;
        show.hoverButton = hit.part == Part::Button ? hit.index : -1;
        show.hoverClose = hit.part == Part::Close;
        show.tip = tip.frame(show.hover, t);
        padNow = uapad::runtime::navLook().shown;
        if (padNow) show.hover = padFocus, show.tip = true;
        show.caretOn = (t / kBlinkMs) % 2 == 0;
        show.dropping = windrag::now().kind == windrag::Kind::Item;
    }

    // ---- what the game has ----

    void readSide(uint32_t base, tw::Side& side) {  // ten slots as the session has them
        for (int i = 0; i < tw::kSlots; ++i) {
            tw::Thing& x = side.slots[i] = tw::Thing{};
            gameitem::Thing t;
            if (!gameitem::read(base + uint32_t(i * iteminfo::kSize), t) || t.count <= 0 || !t.id) continue;
            x.id = t.id, x.count = t.count, x.refine = t.refine, x.identified = t.identified;
            x.name = gameitem::name(t, codePage);
            x.icon = clienttables::itemIcon(t.id, itemwin::iconSide(scale * 0.85f), 4 * scale);
        }
    }

    void read(uint32_t window) {
        readSide(kMine, me);
        readSide(kTheirs, them);
        me.zeny = zeny.shown(int32_t(read32(kMineZeny)));
        them.zeny = int32_t(read32(kTheirZeny));
        zenyNow = int32_t(read32(kZenyNow));
        me.ready = read32(window + kMineLocked) != 0 || read32(window + kOkPressed) != 0;
        them.ready = read32(window + kTheirsLocked) != 0;
        show.traded = read32(window + kTraded) != 0;
        const uint32_t at = read32(window + kNameAt), length = read32(window + kNameLength);
        char name[32] = {};
        if (at && length > 0 && length < sizeof name && readGame(at, name, length))
            partner = utf8Of(widened(std::string(name, length), codePage));
        // 3.0.24-beta.24 (the spec's «Обмін»): what the partner changed within 5 s before your «Готово», and after it
        const bool wasLate = show.late.any();
        const uint32_t t = GetTickCount();
        changed = tw::stamp(themBefore, them, t, changed);
        if (me.ready && !wasReady) show.late = tw::lateBefore(changed, t, show.late);
        wasReady = me.ready;
        show.late = tw::watchLate(themBefore, them, me.ready, show.late);
        themBefore = them;
        if (show.late.any() && !wasLate && tell())
            LOG_INFO("trade: the partner changed the offer just before or after your «Готово» - shown in red");
    }

    tw::Texts words() const {
        tw::Texts t;
        t.title = say(Text::TradeTitle);
        t.partner = partner;
        t.you = say(Text::TradeYou);
        t.zeny = say(Text::TradeZeny);
        t.ready = say(Text::TradeReady);
        t.trade = say(Text::TradeDo);
        t.cancel = say(Text::TradeCancel);
        t.late = say(Text::TradeLate);
        if (refusedAt && GetTickCount64() - refusedAt < kRefusedMs) t.refused = say(Text::TradeZenyRefused);
        t.hint = say(Text::TradeHint);
        t.info = say(Text::ItemsInfo);
        if (!padNow) return t;
        t.hint = settings::fmt(say(Text::TradePadHint), {uapad::buttonLabel(0), uapad::buttonLabel(1)});
        t.info = std::string(uapad::buttonLabel(3)) + ": " + say(Text::ItemsPadCard);
        return t;
    }

    // ---- what is done in it ----

    // The zeny typed - the whole sum, by our own packet: shown to the partner at once, not locked; another may follow
    // it, a lesser one too (3.0.29-beta.54; the game's own field let nothing more be offered after the first). The
    // things stay the game's drop, which puts what it offered into its trade's lists itself
    void offerZeny() {
        const long long sum = zeny.sumOf(show.typed, zenyNow);
        show.typing = false;
        show.typed.clear();
        if (sum <= 0) return;
        const bool sent = itemnet::sendOwn(itempackets::tradeZeny(uint32_t(sum)));
        if (sent) zeny.sent(sum);
        readAt = refusedAt = 0;
        if (tell()) LOG_INFO("trade: %lld zeny offered - %s", sum, sent ? "by our own packet" : "no connection");
    }

    // 0x00ea: the server's word on what was offered at a place (0: the zeny; 0 taken, else not), before the game reads
    // it. Of the zeny it says only that it did not take it - and that it did at «Готово», when the game counts it as
    // given: by its own number of the last thing offered, so ours is put there first
    void answered(int place, int refused) {
        readAt = 0;
        if (place != 0 || !on) return;
        if (refused) {
            zeny.refused();
            refusedAt = GetTickCount64();
            if (tell()) LOG_INFO("trade: the zeny offered not taken by the server - %lld as before", zeny.now());
            return;
        }
        const long long add = zeny.toAdd(int32_t(read32(kMineZeny)));
        const uint32_t mode = gamemode::now();
        const bool told = mode && write32(mode + kOfferedLast, uint32_t(add));
        if (tell()) LOG_INFO("trade: «Готово» taken - %lld zeny of yours%s", add, told ? "" : " (the game not told)");
    }

    // 3.0.24-beta.24: «Готово», «Обмін» and «Скасувати» by our own packets (0x00eb, 0x00ef, 0x00ed) - the server
    // answers both sides (0x00ec, 0x00f0, 0x00ee) and the game follows them
    void ask(int button) {
        if (button == Ready) offerZeny();
        show.typing = false;
        show.typed.clear();
        const bool sent = itemnet::sendOwn(button == Ready   ? itempackets::tradeOk()
                                           : button == Trade ? itempackets::tradeCommit()
                                                             : itempackets::tradeCancel());
        readAt = 0;
        if (tell())
            LOG_INFO("trade: %s %s", button == Ready ? "«Готово»" : button == Trade ? "«Обмін»" : "«Скасувати»",
                     sent ? "sent by our own packet" : "not sent (no connection)");
    }

    bool can(int button) const {
        return button == Ready ? tw::canReady(me) : button == Cancel || tw::canTrade(me, them, show.traded);
    }

    void card(int cell) {  // the item card of what lies there
        if ((cell < tw::kSlots ? me : them).slots[cell % tw::kSlots].count <= 0) return;
        const uint32_t base = cell < tw::kSlots ? kMine : kTheirs;
        const bool asked = infocardwin::showItem(base + uint32_t(cell % tw::kSlots * iteminfo::kSize));
        if (asked) tip.opened(cell);  // 3.0.27-beta.67: no tip under its card
        if (tell()) LOG_INFO("trade: cell %d's card %s", cell, asked ? "asked" : "not shown");
    }

    // A thing of the bag offered as its drag let go over the window does
    bool put(int index, int count) {
        const uint32_t mode = gamemode::now();
        if (!shown || !mode || me.ready || !kTrade.now()) return false;
        gamemode::send(mode, kBagDragMsg, index, count);
        readAt = 0;
        return read32(mode + kDragInfo) == kBagDrag && kTrade.take(mode + kDragInfo);
    }

    bool drop(int gameX, int gameY, uint32_t drag) {
        if (!over(gameX, gameY) || !kTrade.take(drag)) return false;
        readAt = 0;
        if (tell()) LOG_INFO("trade: a drag let go over it - given to the drop of the game's own window");
        return true;
    }

    // ---- the mouse, the keys, the controller ----

    bool mouse(HWND wnd, UINT m, LPARAM lp, LRESULT& result) {
        float x = 0, y = 0;
        if (!at(wnd, m, lp, x, y)) return false;
        if (dragged(m, x, y)) return result = 0, true;
        const tw::Hit hit = tw::hitTest(layout, x - float(layout.x), y - float(layout.y));
        const bool left = m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK, right = m == WM_RBUTTONDOWN;
        if (hit.part == Part::None) {
            if (left || right) show.typing = false;
            return false;
        }
        if (m == WM_MOUSEMOVE) return false;
        if (right && hit.part == Part::Cell) card(hit.index);
        if (left) press(hit, x, y);
        return result = 0, true;
    }

    void press(const tw::Hit& hit, float x, float y) {
        show.typing = hit.part == Part::Zeny && !me.ready;
        if (show.typing) show.typed.clear();
        if (hit.part == Part::Close) ask(Cancel);
        if (hit.part == Part::Button && can(hit.index)) ask(hit.index);
        if (hit.part == Part::Title) grab(x, y);
    }

    bool key(UINT m, WPARAM wp) {
        if (!shown || !show.typing) return false;
        if (m != WM_KEYDOWN && m != WM_SYSKEYDOWN) return m == WM_KEYUP || m == WM_CHAR || m == WM_DEADCHAR;
        if (GetKeyState(VK_MENU) < 0) return false;  // Alt+E and the rest: the game's
        const char digit = wp >= '0' && wp <= '9'                 ? char(wp)
                           : wp >= VK_NUMPAD0 && wp <= VK_NUMPAD9 ? char('0' + (wp - VK_NUMPAD0))
                                                                  : '\0';
        std::string& typed = show.typed;
        if (wp == VK_ESCAPE) {
            show.typing = false;
            typed.clear();
        } else if (wp == VK_RETURN) {
            offerZeny();  // shown to the partner at once, not locked
        } else if (wp == VK_BACK) {
            if (!typed.empty()) typed.pop_back();
        } else if (digit && typed.size() < kMostDigits && !(digit == '0' && typed.empty())) {
            typed += digit;
        }
        return true;  // every key the field's while it types
    }

    void pad(PadCommand c) {
        const bool theirs = padFocus >= tw::kSlots;
        const int cell = padFocus % tw::kSlots, column = cell % tw::kColumns, last = tw::kColumns - 1;
        switch (c) {
            case PadCommand::Up:
                if (cell >= tw::kColumns) padFocus -= tw::kColumns;
                break;
            case PadCommand::Down:
                if (cell < tw::kColumns) padFocus += tw::kColumns;
                break;
            case PadCommand::Left:
                if (column > 0) --padFocus;
                else if (theirs) padFocus = cell + last;  // across to your side's last column
                else windowstack::padCross(win, false);
                break;
            case PadCommand::Right:
                if (column < last) ++padFocus;
                else if (!theirs) padFocus = tw::kSlots + cell - last;  // ... the partner's first
                else windowstack::padCross(win, true);
                break;
            case PadCommand::Next:  // «Готово», then «Обмін»
                if (can(Ready)) ask(Ready);
                else if (can(Trade)) ask(Trade);
                else if (tell()) LOG_INFO("trade: the controller's A - nothing to press yet (the partner not ready)");
                break;
            case PadCommand::Card: card(padFocus); break;
            case PadCommand::Cancel: ask(Cancel); break;
        }
    }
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

bool mouse(HWND game, UINT m, WPARAM, LPARAM lp, LRESULT& result) { return state().mouse(game, m, lp, result); }

bool key(UINT m, WPARAM wp, LPARAM) { return state().key(m, wp); }

bool drop(int x, int y, uint32_t drag) { return state().drop(x, y, drag); }

bool put(int index, int count) { return state().put(index, count); }

bool offered(int index, int id) {
    for (int i = 0; kTrade.now() && i < tw::kSlots; ++i) {
        gameitem::Thing t;
        const bool there = gameitem::read(kMine + uint32_t(i * iteminfo::kSize), t) && t.count > 0;
        if (there && t.index == index && t.id == id) return true;
    }
    return false;
}

void packet(uint16_t id, const uint8_t* p) {
    Window& s = state();
    if (id == 0x00ea) return s.answered(bytes::rd16(p, 2), p[4]);
    if (id == 0x00e7 || id == 0x00ee || id == 0x00f0) s.zeny.clear();  // one begun, given up, done
}

void beforeGameDraw() {
    Window& s = state();
    if (!s.on || !s.game.hold(true) || !s.bagAsked) return;
    s.bagAsked = false;
    itemswin::open();
}

void padCommand(PadCommand c) {
    if (state().shown) state().pad(c);
}

}  // namespace uagfx::win::tradewin
