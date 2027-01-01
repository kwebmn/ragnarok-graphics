#include "win/menu_window.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.hpp"
#include "core/key_binds.hpp"
#include "pad/win/runtime.hpp"
#include "win/ask_buttons.hpp"
#include "win/char_select.hpp"
#include "win/context.hpp"
#include "win/death_recap_watch.hpp"
#include "win/game_wnd.hpp"
#include "win/guild_facts.hpp"
#include "win/live_card.hpp"
#include "win/log.hpp"
#include "win/words.hpp"
#include "uikit/menu_live.hpp"

namespace uagfx::win::menuwin {
namespace {

namespace mw = uagfx::menuwin;
namespace ml = uagfx::uikit::menu;
using settings::Text;

// uaRO.exe's three - the death (UI window 0x13), the death with a Token of Siegfried (0x88) and the menu (0x30), looked
// at in this order: the menu cannot be opened while dead
struct GameWindow {
    mw::Kind kind;
    int id;
    gamewnd::Known known;
};
constexpr GameWindow kWindows[] = {{mw::Kind::Dead, 0x13, {gamewnd::kManager + 0xDC, 0x6992E0, 0x47D9F0}},
                                   {mw::Kind::DeadToken, 0x88, {gamewnd::kManager + 0x218, 0x69A8E8, 0x49B990}},
                                   {mw::Kind::Alive, 0x30, {gamewnd::kManager + 0xD8, 0x699248, 0x47D550}}};
constexpr const char* kGameWindow = "menu: the game's window";

struct State : LiveCard {
    State() : LiveCard(winstack::Win::Menu) {}
    gamewnd::Hidden game;
    uint32_t window = 0;  // the game's, as last found
    ml::Shown show;
    ml::Model model;
    mw::Action asked = mw::Action::Back;  // 3.0.18-beta.121: one of ours pressed, till the context takes it
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

// The game's menu or death window made now, its kind
uint32_t gameWindow(mw::Kind& kind) {
    for (const GameWindow& g : kWindows)
        if (const uint32_t w = g.known.now()) {
            kind = g.kind;
            return w;
        }
    return 0;
}

const char* nameOf(mw::Action a) {
    switch (a) {
        case mw::Action::Revive: return "revive here (Token of Siegfried)";
        case mw::Action::SavePoint: return "the save point";
        case mw::Action::CharSelect: return "character select";
        case mw::Action::Exit: return "exit";
        case mw::Action::Settings: return "settings";
        case mw::Action::Layout: return "arrange the interface";
        case mw::Action::Test: return "the graphics test";
        case mw::Action::Report: return "send a report";
        case mw::Action::Keys: return "the keys";  // 3.0.18-beta.225
        case mw::Action::Account: return "change account (character select, then its «Назад»)";  // .226
        case mw::Action::Back: break;
    }
    return "back to the game";
}

// Its row pressed: the game's window's own button (message 6, its id) - the game does the rest and deletes its window
void press(State& s, int row) {
    if (s.show.keys) {  // 3.0.18-beta.225: «Клавіші»'s one button, «Назад» - the menu's buttons again
        const std::vector<mw::Action> as = mw::actions(s.show.kind);
        s.show.keys = false;
        s.show.focus = int(std::find(as.begin(), as.end(), mw::Action::Keys) - as.begin());
        return;
    }
    mw::Kind kind = mw::Kind::Alive;
    const uint32_t window = gameWindow(kind);
    const std::vector<mw::Action> as = mw::actions(kind);
    if (!window || row < 0 || row >= int(as.size())) return;
    const mw::Action a = as[size_t(row)];
    if (mw::local(a)) {  // 3.0.18-beta.225: «Клавіші» - the card shows the keys, the game's menu stays
        s.show.keys = true;
        s.show.focus = 0;
        if (s.told++ < 30) LOG_INFO("menu: «Клавіші» - the keys list in the card");
        return;
    }
    // 3.0.18-beta.121 (the concept «Ігровий інтерфейс», stage 4): ours - the game's menu closed as by «Повернутися до
    // гри» (its 0x77), then the driver does it (the context takes it: takeAsk)
    const int id = mw::ours(a) ? mw::buttonId(kind, mw::Action::Back) : mw::buttonId(kind, a);
    if (!id) return;
    if (mw::ours(a)) s.asked = a;
    // 3.0.18-beta.226: «Змінити акаунт» - the character select the game opens left by its «Назад» (the login)
    if (a == mw::Action::Account || a == mw::Action::CharSelect) charselectwin::toLogin(a == mw::Action::Account);
    if (s.told++ < 30) LOG_INFO("menu: «%s» pressed - the game's button 0x%X", nameOf(a), unsigned(id));
    gamewnd::press(window, id);
}

// Opened: its safe button in focus, its buttons first
void opened(State& s, mw::Kind kind, bool hits) {
    s.show = ml::Shown{};
    s.show.kind = kind;
    s.show.focus = mw::firstFocus(kind);
    // 3.0.11-beta.277: the death's last hits, taken once as it shows
    if (kind != mw::Kind::Alive && hits) s.show.hits = deathrecapwin::lines(s.show.hitsTitle);
    if (s.told++ < 30)
        LOG_INFO("menu: %s - the new menu shows it", kind == mw::Kind::Alive ? "the game's menu (Esc)"
                                                     : kind == mw::Kind::Dead ? "the death"
                                                                              : "the death (a Token of Siegfried)");
}

}  // namespace

void frame(HWND game, bool on, bool hits, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.turn(on, "menu: [interface] menu");
    s.make("menu", ml::rml(), [&s](Rml::DataModelConstructor& m) {
        ml::bind(m, s.model);
        uikit::on(m, "menu_press", [&s](int row) {
            s.show.focus = row;
            press(s, row);
        });
    });
    mw::Kind kind = mw::Kind::Alive;
    const uint32_t window = inGameWorld() ? gameWindow(kind) : 0;
    if (inGameWorld()) s.game.hold(window, on, kGameWindow);
    const bool other = window != s.window || kind != s.show.kind;
    s.window = on ? window : 0;
    if (!s.open(on && window, game, k, targetWidth, targetHeight)) return;
    if (s.fresh || other) opened(s, kind, hits);
    const bool pad = uapad::runtime::navLook().shown;
    s.show.enter = pad ? pressedBy(padglyph::Button::A) : "Enter";
    s.show.esc = pad ? pressedBy(padglyph::Button::B) : "Esc";
    if (s.show.keys)  // 3.0.24-beta.55 (item 12): the walk mode's line by the player's keys ([keys])
        s.show.lines = mw::keyLines(keybinds::keysList(say(Text::MainKeysList), say(Text::KeysWalkLine),
                                                       Context::get().config.keys, say(Text::KeySpace)));
    uikit::whole(s.live.doc, s.model, ml::modelOf(s.show, say, s.scale, targetHeight));
    s.put([&s](int w, int h) {  // under the picture's middle - the character is seen above it
        const int under = s.targetH / 2 + int(std::lround(30 * s.scale));
        const int tall = h + int(std::lround(8 * s.scale));
        return cardplace::inside((s.targetW - w) / 2, under, w, tall, s.targetW, s.targetH);
    });
}

LiveCard& card() { return state(); }

bool shown() { return state().shown; }

// ZC_RESURRECTION <unit>.L <type>.W: a priest's Resurrection, a leaf - the game takes its «dead» off the player and
// leaves the death's window on the screen (FUN_00590b50)
void packet(uint16_t id, const uint8_t* packet) {
    if (id != 0x0148 || bytes::rd32(packet, 2) != guildfacts::ownAccount()) return;
    bool closed = false;
    for (const GameWindow& g : kWindows)
        if (g.kind != mw::Kind::Alive && g.known.now()) closed = gamewnd::remove(g.id) || closed;
    if (closed && state().told++ < 30) LOG_INFO("menu: raised on the spot - the death's window closed");
}

bool key(UINT m, WPARAM wp, LPARAM) {
    State& s = state();
    if (!s.shown || (m != WM_KEYDOWN && m != WM_KEYUP && m != WM_CHAR)) return false;
    if (s.show.keys && (wp == VK_ESCAPE || (m == WM_CHAR && wp == 0x1B))) {  // 3.0.18-beta.225: back to the buttons
        if (m == WM_KEYDOWN) press(s, 0);
        return true;
    }
    if (wp != VK_UP && wp != VK_DOWN && wp != VK_RETURN) return false;  // Esc and the rest: the game's
    if (m == WM_KEYDOWN)
        padCommand(wp == VK_UP ? PadCommand::Up : wp == VK_DOWN ? PadCommand::Down : PadCommand::Press);
    return true;
}

void beforeGameDraw() {
    State& s = state();
    if (!s.on || !inGameWorld()) return;
    mw::Kind kind = mw::Kind::Alive;
    if (const uint32_t window = gameWindow(kind)) s.game.hold(window, true, kGameWindow);
}

void padCommand(PadCommand c) {
    State& s = state();
    if (!s.shown) return;
    const int last = s.show.keys ? 0 : int(mw::actions(s.show.kind).size()) - 1;
    switch (c) {
        case PadCommand::Up:
        case PadCommand::Down:
            if (Rml::Element* list = s.show.keys ? s.live.doc.byId("keys") : nullptr)  // it is longer than the screen
                uikit::scrollBy(*list, (c == PadCommand::Up ? -60 : 60) * s.scale);
            s.show.focus = std::clamp(s.show.focus + (c == PadCommand::Up ? -1 : 1), 0, last);
            break;
        case PadCommand::Press: press(s, s.show.focus); break;
        case PadCommand::Back: press(s, last); break;
    }
}

uagfx::menuwin::Action takeAsk() {
    const mw::Action a = state().asked;
    state().asked = mw::Action::Back;
    return a;
}

}  // namespace uagfx::win::menuwin
