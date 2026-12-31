#include "win/chatroom_window.hpp"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/settings/strings.hpp"
#include "win/game_camera.hpp"
#include "win/game_edit.hpp"
#include "win/game_memory.hpp"
#include "win/game_wnd.hpp"
#include "win/live_card.hpp"
#include "win/log.hpp"
#include "win/words.hpp"

namespace uagfx::win::chatroomwin {
namespace {

using settings::Text;

// uaRO.exe's: the making window (its edits, radios, the chosen radio, the combo the message 0x27 picks for, the chosen
// places, the places' list). 3.0.11-beta.208: the room's settings (UI window 0x1E, its owner's) - the same kind with
// its own SendMsg (its OK changes the room: the mode's message 0x31)
constexpr gamewnd::Known kMaking{gamewnd::kManager + 0xFC, 0x699968, 0x482220};
constexpr gamewnd::Known kSetup{gamewnd::kManager + 0x100, 0x699A00, 0x482A20};
constexpr const char* kRoomWindow = "chat rooms: the game's room window";
constexpr uint32_t kTitleEdit = 0x70, kPasswordEdit = 0x74, kRadios = 0x78, kRadioChosen = 0x8C, kComboFor = 0x90;
constexpr uint32_t kPlaces = 0x94, kPlacesList = 0xC0;
constexpr int kRadioMsg = 0x95, kPickMsg = 0x27;

// 3.0.18-beta.87 (live windows, group 2): a chat room's setup a live window - its fields the game's, its chips
// and ticks RmlUi's clicks
const char* kLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw crw" data-style-background-color="ground">
<div class="head"><span class="title">{{heading}}</span></div>
<span class="x ctl" data-event-click="cr_pick(8, 0)"><span class="cxa"></span><span class="cxb"></span></span>
<div class="lbl">{{title_label}}</div>
<ua-field class="field ctl" data-class-typing="focus == 1" data-attr-caret="caret_at" data-attr-anchor="caret_from"
  data-event-click="cr_pick(1, 0)">{{title}}<span class="caret" data-if="focus == 1"
  data-class-off="!caret"></span></ua-field>
<div class="lbl">{{limit_label}}</div>
<div class="chips"><span class="chip ctl" data-for="l, i : limits" data-class-on="l == limit"
  data-event-click="cr_pick(2, i)">{{l}}</span></div>
<div class="chips"><span class="tick ctl" data-class-on="!closed" data-event-click="cr_pick(3, 0)"><span
  class="box"></span>{{open_word}}</span>
<span class="tick ctl" data-class-on="closed" data-event-click="cr_pick(4, 0)"><span
  class="box"></span>{{closed_word}}</span></div>
<div class="lbl" data-if="closed">{{password_label}}</div>
<ua-field class="field ctl" data-if="closed" data-class-typing="focus == 2" data-attr-caret="caret_at"
  data-attr-anchor="caret_from" data-event-click="cr_pick(5, 0)">{{stars}}<span class="caret"
  data-if="focus == 2" data-class-off="!caret"></span></ua-field>
<div class="btns"><div class="btn ctl" data-event-click="cr_pick(7, 0)">{{cancel}}</div>
<div class="btn main ctl" data-event-click="cr_pick(6, 0)">{{create}}</div></div>
<div id="ring" class="ring"></div>
</body></rml>)RML";

// What the markup's cr_pick() names
enum class Part { Title = 1, Limit, Open, Closed, Password, Create, Cancel, Close };

struct State : LiveCard {
    State() : LiveCard(winstack::Win::ChatRoom) {}
    gamewnd::Away game;
    std::vector<int> limits;  // the game's place counts
    Rml::String heading, titleLabel, title, limitLabel, openWord, closedWord, passwordLabel, stars, create, cancel;
    int limit = 0;        // the chosen count
    int focus = 0;        // the field with the keys: 1 the title, 2 the password
    bool closed = false;  // with a password
    gamefield::Caret caret;  // 3.0.27-beta.84 (F202): of the field that has the keys, as the game has it
    cardplace::Top top;      // 3.0.27-beta.82: the window's top, kept while it is open
    bool setup = false;      // the room's settings, not a new one's
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

// The making window, or the room's settings (`setup` set) - the one up
uint32_t gameRoom(bool* setup = nullptr) {
    const uint32_t making = kMaking.now(), window = making ? making : kSetup.now();
    if (setup) *setup = window && !making;
    return window;
}

void send(State& s, uint32_t sender, int msg, int a, const char* what) {
    const uint32_t w = gameRoom();
    if (!w) return;
    if (s.told++ < 30) LOG_INFO("chat rooms: %s%s", s.setup ? "the room's settings - " : "", what);
    gamewnd::tell(w, msg, a, 0, 0, sender);
}

void pick(State& s, Part part, int index) {
    const uint32_t w = gameRoom();
    if (!w) return;
    switch (part) {
        case Part::Title: gamewnd::focus(read32(w + kTitleEdit)); break;
        case Part::Password:
            if (s.closed) gamewnd::focus(read32(w + kPasswordEdit));
            break;
        case Part::Limit:
            write32(w + kComboFor, 0);  // the places' combo, as its own pick
            send(s, 0, kPickMsg, index, "the places picked");
            break;
        case Part::Open: send(s, read32(w + kRadios), gamewnd::kButton, kRadioMsg, "open"); break;
        case Part::Closed:
            send(s, read32(w + kRadios + 4), gamewnd::kButton, kRadioMsg, "with a password");
            gamewnd::focus(read32(w + kPasswordEdit));
            break;
        case Part::Create:
            send(s, 0, gamewnd::kButton, gamewnd::kOk,
                 "«Створити» - the window's OK (the game checks and sends)");
            break;
        case Part::Cancel:
        case Part::Close: send(s, 0, gamewnd::kButton, gamewnd::kCancel, "cancelled (the window's 0x77)"); break;
    }
}

// The game's window as it is now, in the markup's words
void fill(State& s, uint32_t window, unsigned codePage) {
    const uint32_t title = read32(window + kTitleEdit), password = read32(window + kPasswordEdit);
    const uint32_t keys = gamewnd::focused();
    const gamefield::Field name = gameedit::read(title, codePage), secret = gameedit::hidden(password);
    const int focus = keys && keys == title ? 1 : keys && keys == password ? 2 : 0;
    std::vector<int> limits;
    const uint32_t from = read32(window + kPlacesList), past = read32(window + kPlacesList + 4);
    if (from && past > from && (past - from) / 4 <= 16)
        for (uint32_t at = from; at < past; at += 4) limits.push_back(int(read32(at)));
    uikit::Values(s.live.doc)(s.limits, std::move(limits))(s.limit, int(read32(window + kPlaces)))(
        s.closed, read32(window + kRadioChosen) == 1)(s.focus, focus)(s.title, name.text)(s.stars, secret.text)(
        s.heading, say(s.setup ? Text::RoomSetupTitle : Text::RoomNewTitle))(s.titleLabel, say(Text::RoomName))(
        s.limitLabel, say(Text::RoomPlaces))(s.openWord, say(Text::RoomOpen))(s.closedWord, say(Text::RoomLocked))(
        s.passwordLabel, say(Text::RoomPassword))(s.create, say(s.setup ? Text::RoomSave : Text::RoomCreate))(
        s.cancel, say(Text::RoomCancel));
    const gamefield::Field& typed = focus == 2 ? secret : name;
    if (s.caret.renew(focus ? &typed : nullptr, GetTickCount64())) gameedit::dirty(s.live.doc);
}

}  // namespace

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.turn(on, "chat rooms: [interface] chat_rooms");
    s.make("chat room setup", kLive, [&s](Rml::DataModelConstructor& m) {
        m.RegisterArray<std::vector<int>>();
        m.Bind("limits", &s.limits);
        m.Bind("heading", &s.heading);
        m.Bind("title_label", &s.titleLabel);
        m.Bind("title", &s.title);
        m.Bind("limit_label", &s.limitLabel);
        m.Bind("open_word", &s.openWord);
        m.Bind("closed_word", &s.closedWord);
        m.Bind("password_label", &s.passwordLabel);
        m.Bind("stars", &s.stars);
        m.Bind("create", &s.create);
        m.Bind("cancel", &s.cancel);
        m.Bind("limit", &s.limit);
        m.Bind("focus", &s.focus);
        m.Bind("closed", &s.closed);
        gameedit::bind(m, s.caret);
        uikit::on(m, "cr_pick", [&s](int part, int index) { pick(s, Part(part), index); });
    });
    const bool world = inGameWorld();
    bool setup = false;
    const uint32_t window = world ? gameRoom(&setup) : 0;
    if (world) s.game.hold(window, on, kRoomWindow);
    const bool another = std::exchange(s.setup, setup) != setup;
    if (!s.open(on && window, game, k, targetWidth, targetHeight)) {
        s.top.shut();
        return;
    }
    if (s.fresh || another)
        LOG_INFO("chat rooms: the game's %s - the new card shows it",
                 setup ? "room settings (UI window 0x1E)" : "making window (Alt+C)");
    fill(s, window, codePage);
    s.put([&s](int w, int h) {
        const int opened = cardplace::box(w, h, s.targetW, s.targetH).y;
        return cardplace::across(w, h, s.targetW, s.targetH, s.top.of(opened));
    }, ".field, .chip, .tick, .btn, .x");
}

bool close() {
    State& s = state();
    if (!s.shown || !gameRoom()) return false;
    send(s, 0, gamewnd::kButton, gamewnd::kCancel, "Esc - cancelled (the window's 0x77)");
    return true;
}

void beforeGameDraw() {
    State& s = state();
    if (s.on && inGameWorld()) s.game.hold(gameRoom(), true, kRoomWindow);
}

LiveCard& card() { return state(); }

}  // namespace uagfx::win::chatroomwin
