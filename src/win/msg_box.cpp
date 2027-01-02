#include "win/msg_box.hpp"

#include <cstdint>
#include <string>
#include <vector>

#include "core/ask_card.hpp"
#include "core/game_words.hpp"
#include "core/login_refusals.hpp"
#include "core/net_reconnect.hpp"
#include "core/play_limit.hpp"
#include "core/settings/strings.hpp"
#include "core/window_list.hpp"
#include "pad/win/runtime.hpp"
#include "win/ask_buttons.hpp"
#include "win/code_detour.hpp"
#include "win/code_page.hpp"
#include "win/game_memory.hpp"
#include "win/game_wnd.hpp"
#include "win/live_card.hpp"
#include "win/log.hpp"
#include "win/login_card.hpp"
#include "win/login_refusal.hpp"
#include "win/net_trail.hpp"
#include "win/play_limit.hpp"
#include "win/real_ddraw.hpp"
#include "win/words.hpp"

namespace uagfx::win::msgboxwin {
namespace {

namespace ac = uagfx::askcard;
using settings::Text;

// uaRO.exe's: ErrorMsg (thiscall, the manager; the words, the kind: 0 OK, 2 Yes and No, 4 OK and Cancel; three more)
// and the wait (the manager; the words, one more) - their first instructions, whole; the box at the manager's + 0x70,
// the error's class and the wait's (message 6 with a button's id: the game's + 0x224 set, its wait ends); what its
// Enter answers + 0x58 (FUN_00454f00; 3.0.29-beta.59: it was taken for its Esc's, and + 0x5C for its Enter's)
constexpr uint32_t kErrorMsg = 0x4CEDF0, kWaitMsg = 0x4CEFA0, kBoxAt = gamewnd::kManager + 0x70;
const uint8_t kErrorCode[] = {0x55, 0x8B, 0xEC, 0x64, 0xA1, 0x00, 0x00, 0x00, 0x00};
const uint8_t kWaitCode[] = {0x55, 0x8B, 0xEC, 0x6A, 0xFF};
constexpr uint32_t kErrorClass = 0x697940, kWaitClass = 0x6978A8, kEnterAnswer = 0x58;
// 3.0.11-beta.172: the words the game asks with to open ragnarok.co.kr (FUN_005A40C0); the answers ErrorMsg returns
constexpr uintptr_t kKoreanSiteAsk = 0x6D8258, kKoreanSiteAsk2 = 0x6D8210;
constexpr int kOkAnswer = 0x76, kNoAnswer = 0x77;
// 3.0.11-beta.173: msgstringtable's «Failed to Connect» line; 3.0.29-beta.72: its «Server Closed.»
constexpr int kNoServerLine = 1, kClosedLine = 4;
// 3.0.11-beta.196 (the tester: «віконечко пліс вейт, теж треба в загальний стиль переробити» - and the ones «при зміні
// на "інший персонаж"»): the game's own «Please wait...» - UI window 6 (class 0x698370, MakeWindow puts it in the
// manager's list + 0x38 with no field of its own; its words msgstringtable's 0x79) - as the wait's card too
constexpr gamewnd::Listed kPleaseWait{0x698370};
constexpr int kPleaseWaitLine = 0x79;
constexpr int kMostWaitsTold = 12;
using ErrorFn = int(__attribute__((thiscall)) *)(uint32_t manager, const char* text, int kind, int a, int b, int c);
using WaitFn = int(__attribute__((thiscall)) *)(uint32_t manager, const char* text, int a);

uintptr_t g_error = 0, g_wait = 0;  // the copies of their first instructions, then on to the rest

// 3.0.18-beta.74 (the big six, F): the box a live document - its message wrapped by RmlUi, its buttons a row by
// flexbox, RmlUi's clicks
const char* kLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw mw" data-style-background-color="ground">
<div class="head"><span class="title">{{title}}</span></div>
<div class="msg">{{message}}</div>
<div class="btns"><div class="btn ctl" data-for="b, i : buttons" data-class-main="b.main" data-event-click="press_btn(i)">
  {{b.label}}<span class="key" data-if="b.key != ''">{{b.key}}</span></div></div>
<div id="ring" class="ring"></div>
</body></rml>)RML";

struct State : LiveCard {
    // 3.0.18-beta.78 (R-8WH7KM: «Please wait…» and the login's errors not seen): outside the world too
    State() : LiveCard(winstack::Win::Message) { live.anywhere = true; }
    std::vector<AskButton> buttons;
    Rml::String title, message;
    gamewnd::Hidden game;
    // 3.0.18-beta.4: the game's «Please wait...» windows, held hidden while the card is on; 3.0.27-beta.80: all of them
    windowlist::Held waits;
    uint32_t waitTold = 0;  // the one of them the log has told
    unsigned codePage = 0;
    std::string text;                      // the box's words as the game gave them (its code page)
    bool ownWords = false;                 // 3.0.11-beta.172: `text` is the card's own (UTF-8), not the game's
    ac::Kind kind = ac::Kind::Message;     // the box's
    ac::Kind showing = ac::Kind::Message;  // the card's now: the box's, or a wait
    size_t chosen = 0;                     // 3.0.29-beta.59: the button Enter presses, lit gold
    bool boxCame = false;                  // ... a new box since the last frame: its own to begin with
    int told = 0;
    int toldWaits = 0;       // 3.0.27-beta.80: the waits' own count (they left none for the boxes' words)
    bool toldAgain = false;  // a call while its box is up logged (once a box)
    // 3.0.22-beta.3 (ideas 1, 2): a drop's box - its words with the cause (UTF-8), the re-login's countdown
    bool relogin = true;
    std::string dropWords;
    ULONGLONG reloginAt = 0;
    int reloginShown = -1;
    reconnect::Tries tries;
};

State& state() {
    static State s;
    return s;
}

std::string utf8(const State& s, const std::string& game) { return utf8Of(widened(game, s.codePage)); }

std::string copied(const char* text) {
    if (!text) return "";
    char buf[600] = {};
    if (!readGame(uint32_t(reinterpret_cast<uintptr_t>(text)), buf, sizeof buf - 1)) return "";
    buf[sizeof buf - 1] = 0;
    return buf;
}

int __attribute__((thiscall)) errorMsg(uint32_t manager, const char* text, int kind, int a, int b, int c) {
    State& s = state();
    // 3.0.11-beta.172: the game's offers to open ragnarok.co.kr (after three wrong passwords, and its code 0x10) -
    // answered «no» unseen: a yes there opens a Korean site and closes the game
    if (uintptr_t(text) == kKoreanSiteAsk || uintptr_t(text) == kKoreanSiteAsk2) {
        if (s.told++ < 30) LOG_INFO("messages: the game's offer to open ragnarok.co.kr - answered no unseen");
        return kNoAnswer;
    }
    // 3.0.11-beta.173: «Failed to Connect to Server.» for a login the new card took - answered unseen, the card's
    // status line says it and the login is sent again by itself. 3.0.29-beta.72: «Server Closed.» on the way in too -
    // the servers behind the one asked are not up yet, the next try finds them
    if (loginwin::active() && !read32(kBoxAt)) {
        nettrail::Drop d;
        const bool silent = text == gamewnd::message(kNoServerLine);
        const bool early = text == gamewnd::message(kClosedLine) && nettrailwin::lastDrop(reconnect::kOwnBoxMs, d) &&
                           reconnect::tryLater(d);
        if ((silent || early) &&
            loginwin::connectFailed(silent ? srvstatus::State::Down : srvstatus::State::NotReady)) {
            if (s.told++ < 30)
                LOG_INFO("messages: «%s» for the login - on the card's line",
                         silent ? "Failed to Connect to Server." : "Server Closed.");
            return kOkAnswer;
        }
    }
    // 3.0.11-beta.172: the server's refusal of a login the new login card shows in words - its box answered unseen;
    // the others in the card's words
    const int refusal = loginrefusal::handlingCode();
    if (refusal >= 0 && loginwin::active() && !read32(kBoxAt)) {
        const loginerr::Refusal r = loginerr::refusal(refusal);
        if (r.inlineOnly) {
            if (s.told++ < 30)
                LOG_INFO("messages: the server's refusal (code %d) - in words on the login card", refusal);
            return kOkAnswer;
        }
        s.text = loginerr::words(r, language(), loginwin::account(),
                                 utf8(s, loginrefusal::handlingUntil()));
        // 3.0.24-beta.31: a forbidden login (6) after the daily play-time limit's kick in this game - the server's
        // block for being kicked too often (core/play_limit)
        if (refusal == 6 && playlimitwin::kickedWithin(playlimit::kBlockRecentMs)) {
            s.text += "\n" + playlimit::blockedWords(language());
            LOG_INFO("messages: the forbidden login after the play limit's kick - its reason under it");
        }
        s.ownWords = true;
        s.kind = ac::Kind::Message;
        s.toldAgain = false;
        s.boxCame = true;
        if (s.told++ < 30) LOG_INFO("messages: the server's refusal (code %d) - the box in the card's words", refusal);
        return reinterpret_cast<ErrorFn>(g_error)(manager, text, kind, a, b, c);
    }
    const std::string words = copied(text);
    const bool up = read32(kBoxAt) != 0;
    const std::string line = up && s.ownWords ? utf8(s, words) : words;
    // 3.0.29-beta.70 (R-QHN995: nine thousand «Failed to Connect to Server.» in a box left up for a minute and a
    // half, no memory to draw them): a line the box has already - answered as the game answers while its box is up,
    // its own box not given the line again either
    if (up && b && ac::boxHas(s.text, line)) {
        if (!s.toldAgain) LOG_INFO("messages: the box has the line already, not added again - «%s»", words.c_str());
        s.toldAgain = true;
        return kNoAnswer;
    }
    // 3.0.11-beta.170 (R-KD2UQQ): a box up already - the game adds the line only when the call asks (b), else it
    // answers the call at once (its login asks again each turn while «Failed to Connect to Server.» is up)
    s.text = ac::boxWords(s.text, line, up, b != 0);
    if (!up) s.ownWords = false;
    if (!up) {
        s.kind = kind == 2 ? ac::Kind::Question : kind == 4 ? ac::Kind::Choice : ac::Kind::Message;
        s.toldAgain = false;
        s.boxCame = true;
        if (s.told++ < 30) LOG_INFO("messages: the game's box (kind %d) - «%s»", kind, words.c_str());
        // 3.0.22-beta.3 (idea 1): a box right after a drop says its cause; (idea 2) a network's drop on a map counts
        // down to a re-login
        nettrail::Drop d;
        s.reloginAt = 0;
        // 3.0.29-beta.72: a server's notice too, whose own box comes at once (ownBox)
        if (s.kind == ac::Kind::Message && nettrailwin::lastDrop(3000, d) &&
            reconnect::ownBox(d, GetTickCount() - d.ms)) {
            // 3.0.24-beta.31: the server's daily play-time limit's kick in its words (win/play_limit)
            playlimit::Notice limit;
            int pastMin = 0;
            const bool limited = playlimitwin::kick(d, limit, pastMin);
            const std::string cause = limited ? playlimit::words(limit, playlimit::wordsIn(language()), true, pastMin)
                                              : reconnect::words(d, language());
            if (!cause.empty()) {
                s.dropWords = utf8(s, s.text) + "\n" + cause;
                s.text = s.dropWords;
                s.ownWords = true;
                LOG_INFO("messages: the drop's cause under the box - %s", cause.c_str());
            }
            const ULONGLONG now = GetTickCount64();
            if (s.relogin && reconnect::worthy(d) && s.tries.allow(now) && !cause.empty()) {
                s.reloginAt = now + ULONGLONG(reconnect::kCountdownS) * 1000;
                s.reloginShown = -1;
                LOG_INFO("messages: a network's drop on a map - in again by itself in %d s (Esc cancels)",
                         reconnect::kCountdownS);
            }
        }
    } else if (b) {
        // 3.0.29-beta.51: the re-login's countdown writes the words anew each second - with the line added
        if (s.reloginAt) s.dropWords = ac::boxWords(s.dropWords, utf8(s, words), true, true);
        if (s.told++ < 30) LOG_INFO("messages: a line added to the game's box - «%s»", words.c_str());
    } else if (!s.toldAgain) {
        s.toldAgain = true;
        LOG_INFO("messages: the game asks for its box again while it is up («%s») - answered at once, as the game does",
                 words.c_str());
    }
    return reinterpret_cast<ErrorFn>(g_error)(manager, text, kind, a, b, c);
}

int __attribute__((thiscall)) waitMsg(uint32_t manager, const char* text, int a) {
    State& s = state();
    if (!read32(kBoxAt)) {
        s.text = copied(text);
        s.ownWords = false;
        s.kind = ac::Kind::Wait;
        if (s.told++ < 30) LOG_INFO("messages: the game's wait - «%s»", s.text.c_str());
    }
    return reinterpret_cast<WaitFn>(g_wait)(manager, text, a);
}

// The game's box up now: the error's or the wait's
uint32_t gameBox(bool& wait) {
    const uint32_t b = read32(kBoxAt), cls = b ? read32(b) : 0;
    wait = cls == kWaitClass;
    return wait || cls == kErrorClass ? b : 0;
}

bool showWait(uint32_t w, bool on) { return write32(w + gamewnd::kShown, on ? 1 : 0); }

// 3.0.27-beta.80 (F192): every one of them out of sight - the choice of a character opens one (0x5A17F5), the map
// server's address another behind it in the list (0x5A4A6B): the first alone was hidden, the other stood in its old
// look beside the card till the map
void hideWaits(State& s, const std::vector<uint32_t>& now) {
    const int hidden = s.waits.hide(now, [](uint32_t w) { return read32(w + gamewnd::kShown) != 0; }, showWait);
    if (hidden > 0 && now.size() > 1 && s.toldWaits++ < kMostWaitsTold)
        LOG_INFO("messages: %d more of the game's «Please wait» windows hidden - %zu of them in its list", hidden,
                 now.size());
}

void pressId(State& s, int id, const char* why) {
    bool wait = false;
    const uint32_t b = gameBox(wait);
    if (!b || wait || !id) return;
    if (s.told++ < 30) LOG_INFO("messages: the box answered 0x%X (%s)", unsigned(id), why);
    gamewnd::press(b, id);
}

void press(State& s, ac::Button b) { pressId(s, ac::gameButton(b), "its button"); }

// The card's button pressed by a key; false: no box up that waits for one
bool answer(State& s, size_t button, const char* why) {
    const std::vector<ac::Button> bs = ac::buttons(s.showing);  // none of a wait's
    bool wait = false;
    const uint32_t b = s.shown && button < bs.size() ? gameBox(wait) : 0;
    if (!b || wait) return false;
    pressId(s, ac::gameButton(bs[button]), why);
    return true;
}

// 3.0.22-beta.3 (idea 2): the countdown, then the box answered and the login in again
void countDown(State& s) {
    if (!s.reloginAt) return;
    const ULONGLONG now = GetTickCount64();
    if (!s.shown && now > s.reloginAt + 3000) {
        s.reloginAt = 0;  // the box gone some other way
    } else if (now >= s.reloginAt) {
        s.reloginAt = 0;
        s.tries.tried(now);
        loginwin::relogin();
        LOG_INFO("messages: the countdown over - the box answered, the login in again by itself");
        press(s, ac::Button::Ok);
    } else if (const int left = int((s.reloginAt - now + 999) / 1000); left != s.reloginShown) {
        s.reloginShown = left;
        s.text = s.dropWords + "\n" + reconnect::countdown(left, language());
    }
}

void fill(State& s) {
    // 3.0.11-beta.218 (core/game_words): the game's own Korean ones in the player's language, its colour marks out
    const std::string known = s.ownWords ? std::string() : gamewords::known(s.text, language());
    const std::string words = s.ownWords       ? s.text
                              : !known.empty() ? known
                                               : utf8(s, gamewords::withoutColours(s.text));
    const bool pad = uapad::runtime::navLook().shown && !padglyph::keyCaps();  // the arrows' ring: the keys' words
    uikit::put(s.live.doc, "buttons", s.buttons, askButtons(s.showing, pad, s.chosen));
    uikit::Values(s.live.doc)(s.title, say(s.showing == ac::Kind::Wait ? Text::MsgWaitTitle : Text::MsgTitle))(
        s.message, words);
}

}  // namespace

void install() {
    static bool done = false;
    if (done) return;
    done = true;
    g_error = codedetour::detour(kErrorMsg, kErrorCode, sizeof kErrorCode, reinterpret_cast<const void*>(&errorMsg));
    g_wait = codedetour::detour(kWaitMsg, kWaitCode, sizeof kWaitCode, reinterpret_cast<const void*>(&waitMsg));
    LOG_INFO("messages: the game's message box's words %s, its wait's %s",
             g_error ? "caught" : "not caught (another build)", g_wait ? "caught" : "not caught (another build)");
}

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.codePage = codePage;
    countDown(s);
    s.turn(on, "messages: [interface] messages");
    s.make("message box", kLive, [&s](Rml::DataModelConstructor& m) {
        uikit::rows<AskButton>(m, "label", &AskButton::label, "key", &AskButton::key, "main", &AskButton::main);
        m.Bind("buttons", &s.buttons);
        m.Bind("title", &s.title);
        m.Bind("message", &s.message);
        uikit::on(m, "press_btn", [&s](int i) {
            const std::vector<ac::Button> bs = ac::buttons(s.showing);
            if (i >= 0 && i < int(bs.size())) press(s, bs[size_t(i)]);
        });
    });
    bool wait = false;
    uint32_t box = g_error || g_wait ? gameBox(wait) : 0;
    s.game.hold(box, on, nullptr);
    // 3.0.18-beta.4 (the tester: «все ще трапляються старі «Please wait...», на аккаунтах на які раніше не заходив»):
    // the game's «Please wait...» windows hidden whatever box the card shows, given back when the card is off
    const std::vector<uint32_t> waits = kPleaseWait.all();
    if (on) hideWaits(s, waits);
    else s.waits.giveBack(waits, showWait);
    if (!box && !waits.empty()) {  // 3.0.11-beta.196: no box of the manager's - its «Please wait...»
        box = waits.front();
        wait = true;
        s.text = copied(gamewnd::message(kPleaseWaitLine));
        s.ownWords = false;
        s.kind = ac::Kind::Wait;
        if (box != s.waitTold && s.toldWaits++ < kMostWaitsTold)
            LOG_INFO("messages: the game's «Please wait» window (UI window 6) - «%s»", s.text.c_str());
        s.waitTold = box;
    } else {
        s.waitTold = 0;
    }
    if (!s.open(on && box && !s.text.empty(), game, k, targetWidth, targetHeight)) return;
    s.showing = wait ? ac::Kind::Wait : s.kind;
    if (s.boxCame && !wait) {
        s.boxCame = false;
        s.chosen = ac::enterButton(s.kind, int(read32(box + kEnterAnswer)));
    }
    fill(s);
    s.put([&s](int w, int h) { return cardplace::box(w, h, s.targetW, s.targetH); }, ".btn");
}

void setRelogin(bool on) { state().relogin = on; }

bool key(UINT m, WPARAM wp, LPARAM lp) {
    State& s = state();
    if (!s.shown || m != WM_KEYDOWN) return false;
    // 3.0.29-beta.59: the key that opened the box held on - its repeats answer nothing (the menu's Enter and «quit?»)
    const bool held = (lp & (1 << 30)) != 0;
    if (held && (wp == VK_RETURN || wp == VK_ESCAPE)) return asking();
    if (s.reloginAt && wp == VK_ESCAPE) {  // 3.0.22-beta.3: the re-login cancelled
        s.reloginAt = 0;
        s.text = s.dropWords;
        LOG_INFO("messages: the re-login cancelled (Esc) - the box as it was");
        return true;
    }
    if (wp == VK_RETURN) return answer(s, s.chosen, "Enter");
    if (wp == VK_ESCAPE) return close();
    // 3.0.29-beta.59: two of them - any way is the other one; a held arrow (one walks by it) a step at most, ↑ ↓ none:
    // the ring of win/key_nav would stand on one button, the gold on the other
    const size_t n = ac::buttons(s.showing).size();
    const bool across = wp == VK_LEFT || wp == VK_RIGHT || wp == VK_TAB;
    if (n < 2 || (!across && wp != VK_UP && wp != VK_DOWN)) return false;
    if (across && !held) s.chosen = (s.chosen + 1) % n;
    return true;
}

bool asking() {  // 3.0.11-beta.203: a box that asks or tells (not the wait's card)
    const State& s = state();
    return s.shown && s.showing != ac::Kind::Wait;
}

bool close() { return answer(state(), ac::refusing(state().showing), "Esc"); }

void beforeGameDraw() {
    State& s = state();
    if (!s.on) return;
    bool wait = false;
    s.game.hold(gameBox(wait), true, nullptr);
    hideWaits(s, kPleaseWait.all());  // 3.0.11-beta.196
}

void padCommand(PadCommand c) {
    State& s = state();
    if (!s.shown) return;
    const std::vector<ac::Button> bs = ac::buttons(s.showing);
    const size_t i = c == PadCommand::First ? 0 : 1;
    if (i < bs.size()) press(s, bs[i]);
    else if (c == PadCommand::Second) close();
}

LiveCard& card() { return state(); }

}  // namespace uagfx::win::msgboxwin
