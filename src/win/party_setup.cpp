#include "win/party_setup.hpp"

#include <cstdint>

#include "core/party_setup.hpp"
#include "pad/win/runtime.hpp"
#include "win/ask_buttons.hpp"
#include "win/game_memory.hpp"
#include "win/game_wnd.hpp"
#include "win/live_card.hpp"
#include "win/log.hpp"
#include "win/party_panel.hpp"
#include "win/words.hpp"
#include "uikit/party_setup_live.hpp"

namespace uagfx::win::partysetupwin {
namespace {

namespace ps = uagfx::partysetup;
namespace pl = uagfx::uikit::partysetup;

// uaRO.exe's: the window; the leader's flag (the 0x0101/0x00fb the game keeps)
constexpr gamewnd::Known kSetup{gamewnd::kManager + 0x158, 0x699B30, 0x485650};
constexpr uint32_t kLeader = 0x772D34;

struct State : LiveCard {
    State() : LiveCard(winstack::Win::PartySetup) {}
    gamewnd::Behind game{kSetup, "party setup: the game's «Config Party»"};
    ps::Show show;
    pl::Model model;
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

void send(State& s, uint32_t sender, int id, const char* what) {
    const uint32_t window = kSetup.now();
    if (!window) return;
    if (s.told++ < 30) LOG_INFO("party setup: %s - the game's 0x%X", what, unsigned(id));
    gamewnd::tell(window, gamewnd::kButton, id, 0, 0, sender);
}

// 3.0.24-beta.155 (R-P2WMJ4): a row's radio button - only one the game made (its window's mode) and a game object (its
// vtable in uaRO.exe's): the experience row's pointers are the heap's leftovers while a party is being made
uint32_t radio(uint32_t window, int row, int choice) {
    if (row < 0 || row > 2 || choice < 0 || choice > 1 || !ps::rowMade(read32(window + ps::kMode), row)) return 0;
    const uint32_t button = read32(window + ps::kRows[row].buttons + 4 * uint32_t(choice));
    return gameObject(button) ? button : 0;
}

void choose(State& s, int row, int choice) {
    const uint32_t window = kSetup.now();
    if (!window || row < 0 || row > 2 || choice < 0 || choice > 1) return;
    if (!ps::changeable(s.show, row)) return;  // 3.0.11-beta.200: the things' as the party was made
    if (const uint32_t button = radio(window, row, choice)) {
        send(s, button, ps::kChooseMsg, "a choice pressed (its radio button)");
        return;
    }
    static int told = 0;
    if (told++ < 5)
        LOG_INFO("party setup: row %d's choice not pressed - the game made no radio button there (its window's mode "
                 "0x%X)",
                 row, unsigned(read32(window + ps::kMode)));
}

}  // namespace

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    (void)codePage;
    State& s = state();
    s.turn(on, "party setup: [interface] party_setup");
    s.make("psetup", pl::rml(), [&s](Rml::DataModelConstructor& m) {
        pl::bind(m, s.model);
        uikit::on(m, "party_choose", [&s](int row, int choice) { choose(s, row, choice); });
        uikit::on(m, "party_ok", [&s] { send(s, 0, gamewnd::kOk, "OK"); });
        uikit::on(m, "party_cancel", [&s] { send(s, 0, gamewnd::kCancel, "cancel"); });
    });
    const uint32_t window = s.game.hold(on);
    if (!s.open(on && window, game, k, targetWidth, targetHeight)) return;
    if (s.fresh) {
        s.show = ps::Show{};
        LOG_INFO("party setup: the game's «Config Party» - the new card shows it");
    }
    for (int r = 0; r < 3; ++r) {
        s.show.values[r] = read32(window + ps::kRows[r].value) ? 1 : 0;
        s.show.present[r] = radio(window, r, 0) && radio(window, r, 1);  // 3.0.24-beta.155: made ones alone
    }
    const bool made = partywin::membersKept() > 0;  // none while the party is being made
    s.show.canChange = !made || read32(kLeader) != 0;
    s.show.thingsFixed = made;  // 3.0.11-beta.200: a party already - its experience alone sent
    const bool pad = uapad::runtime::navLook().shown;
    if (!pad) s.show.focus = -1;
    uikit::whole(s.live.doc, s.model,
                 pl::modelOf(s.show, say, pad ? pressedBy(padglyph::Button::A) : "",
                             pad ? pressedBy(padglyph::Button::B) : "Esc"));
    s.put([&s](int w, int h) { return cardplace::middle(w, h, s.targetW, s.targetH); });
}

LiveCard& card() { return state(); }

bool close() {
    State& s = state();
    if (!s.shown) return false;
    send(s, 0, gamewnd::kCancel, "Esc - cancel");
    return true;
}

void beforeGameDraw() {
    State& s = state();
    if (s.on) s.game.hold(true);
}

void padCommand(PadCommand c) {
    State& s = state();
    if (!s.shown) return;
    int& row = s.show.focus;
    switch (c) {
        case PadCommand::Up: row = ps::stepped(s.show, -1); break;
        case PadCommand::Down: row = ps::stepped(s.show, 1); break;
        case PadCommand::Left:
        case PadCommand::Right:
            if (row < 0) row = ps::stepped(s.show, 1);
            choose(s, row, c == PadCommand::Right ? 1 : 0);
            break;
        case PadCommand::Ok: send(s, 0, gamewnd::kOk, "the controller's OK"); break;
        case PadCommand::Cancel: send(s, 0, gamewnd::kCancel, "the controller's cancel"); break;
    }
}

}  // namespace uagfx::win::partysetupwin
