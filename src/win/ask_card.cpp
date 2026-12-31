#include "win/ask_card.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "core/ask_card.hpp"
#include "core/char_status.hpp"
#include "core/game_field.hpp"
#include "core/guild_tabs.hpp"
#include "core/reference_index.hpp"
#include "core/settings/strings.hpp"
#include "core/weight_fit.hpp"
#include "pad/win/runtime.hpp"
#include "win/ask_buttons.hpp"
#include "win/cart_window.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/game_edit.hpp"
#include "win/game_memory.hpp"
#include "win/game_mode.hpp"
#include "win/game_wnd.hpp"
#include "win/live_card.hpp"
#include "win/log.hpp"
#include "win/reference_load.hpp"
#include "win/storage_window.hpp"
#include "win/words.hpp"

namespace uagfx::win::askcardwin {
namespace {

namespace ac = uagfx::askcard;
using settings::Text;

// uaRO.exe's: the windows' manager's small windows (their message 6: 0x76 accept / OK, 0x77 decline - each deletes its
// window and tells the game mode), the inputs first; what the log calls each, the card's title and its words - with
// the name of who asks, and without
struct GameAsk {
    ac::Kind kind;
    gamewnd::Known window;
    const char* name;
    Text title, named, any;
};
constexpr GameAsk kAsks[] = {
    {ac::Kind::Number, {gamewnd::kManager + 0x160, 0x6989F8, 0x4759E0}, "an NPC's number", Text::AskNumberTitle,
     Text::AskTypeHint, Text::AskTypeHint},
    {ac::Kind::Text, {gamewnd::kManager + 0x164, 0x698A90, 0x475DB0}, "an NPC's words", Text::AskTextTitle,
     Text::AskTypeHint, Text::AskTypeHint},
    {ac::Kind::Trade, {gamewnd::kManager + 0x110, 0x6994A8, 0x47E8E0}, "a trade's request", Text::AskTradeTitle,
     Text::AskTrade, Text::AskTradeAny},
    {ac::Kind::Party, {gamewnd::kManager + 0x120, 0x6995D8, 0x47FDB0}, "a party's invitation", Text::AskPartyTitle,
     Text::AskParty, Text::AskPartyAny},
    {ac::Kind::Guild, {gamewnd::kManager + 0x134, 0x6998D0, 0x480B80}, "a guild's invitation", Text::AskGuildTitle,
     Text::AskGuild, Text::AskGuildAny},
    {ac::Kind::Friend, {gamewnd::kManager + 0x1DC, 0x69A258, 0x48D610}, "a friend's request", Text::AskFriendTitle,
     Text::AskFriend, Text::AskFriendAny},
    // 3.0.27-beta.4: another guild's alliance (UI window 0x48, FUN_004629e0's; its SendMsg FUN_00462a40 keeps the
    // asker's account at +0x60 - message 0x4a from the 0x0171 handler)
    {ac::Kind::Alliance, {gamewnd::kManager + 0x138, 0x697EA8, 0x462A40}, "a guild's alliance", Text::AskAllianceTitle,
     Text::AskAlliance, Text::AskAllianceAny}};
constexpr uint32_t kAllianceAsker = 0x60, kEdit = 0x60;  // an input's field at the same place
constexpr int kAllianceWindow = 0x48, kOk = 0x76;
constexpr ULONGLONG kNameMs = 60000;
// 3.0.11-beta.155: the game's «how many» window (UI window 0xF, «UIItemDropCntWnd» - 6 / 0x76 its only button, OK; what
// it is for + 0x30 - 0 the ground, 6 the bag, 7 the storage, 8 the cart ...) - made once and shown or hidden (the
// manager's FUN_004d4090(0xF, 1 / 0)); the most from the game mode's drag (its count + 0x33C, as the game fills the
// field)
constexpr gamewnd::Known kCount{gamewnd::kManager + 0xA0, 0x69B2B0, 0x4AD2E0};
constexpr uint32_t kCountFor = 0x30, kShowWindow = 0x4D4090, kDragCount = 0x33C;
constexpr uint32_t kDragPlace = 0x330;  // 3.0.18-beta.156: the drag's thing's place (FUN_005707d0 0x3C: [0xCC])
constexpr int kCountWindow = 0xF, kEndDragMsg = 0x13;
using ShowFn = int(__attribute__((thiscall)) *)(uint32_t manager, int id, int show);

struct Named {
    std::string name;  // in the game's code page
    ULONGLONG at = 0;
};

// 3.0.24-beta.7: «Скільки штук» of the driver's own (askCount) - no game window behind it
struct OwnCount {
    std::string title;
    std::string limit;  // 3.0.24-beta.22: what fits where the stack goes, said under the title
    int most = 0;
    std::function<void(int)> done;
    std::string field;
    int chosen() const { return std::clamp(field.empty() ? most : std::atoi(field.c_str()), 0, most); }
};

// 3.0.18-beta.81 (item 4): the request or input card a live window - its message wrapped, its buttons a flex row
const char* kLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw mw" data-style-background-color="ground">
<div class="head"><span class="title">{{title}}</span></div>
<div class="msg" data-if="message != ''">{{message}}</div>
<ua-field class="field" data-if="input" data-attr-caret="caret_at" data-attr-anchor="caret_from">{{field}}<span
  class="caret" data-class-off="!caret"></span></ua-field>
<div class="quick" data-if="quick.size > 0"><div class="btn ctl" data-for="q, i : quick" data-event-click="ask_quick(i)">{{q}}</div></div>
<div class="btns"><div class="btn ctl" data-for="b, i : buttons" data-class-main="b.main" data-event-click="ask_press(i)">
  {{b.label}}<span class="key" data-if="b.key != ''">{{b.key}}</span></div></div>
<div id="ring" class="ring"></div>
</body></rml>)RML";
struct State : LiveCard {
    State() : LiveCard(winstack::Win::Ask) {}
    std::vector<AskButton> buttons;
    std::vector<Rml::String> quick;
    Rml::String title, message, field;
    bool input = false;
    gamefield::Field typed;  // 3.0.27-beta.84 (F202): the field that has the keys, as the game has it, and its caret
    gamefield::Caret caret;
    gamewnd::Hidden requests[std::size(kAsks)];
    gamewnd::Away inputs[std::size(kAsks)], counter;
    bool counts = false;  // 3.0.11-beta.155: [interface] counts
    std::optional<OwnCount> own;
    unsigned codePage = 0;
    ac::Kind kind = ac::Kind::Trade;  // what the card shows now, the game's window it is of
    uint32_t window = 0;
    int most = 0;                                    // a count's
    Named names[size_t(ac::Kind::Alliance) + 1];     // who asked last, by the kind
    uint32_t allianceAsker = 0;  // 3.0.27-beta.4: 0x0171's asker (the game's window keeps it too)
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

// The game's small window made now (the inputs first); null: none
const GameAsk* asked() {
    for (const GameAsk& a : kAsks)
        if (a.window.now()) return &a;
    return nullptr;
}

// Each of them out of sight while ours is on, one behind another too: a request's window hidden, an input's moved off
// the screen - its field still has the keys (and the controller's typing)
void hold(State& s, bool on) {
    for (size_t i = 0; i < std::size(kAsks); ++i) {
        const uint32_t window = kAsks[i].window.now();
        if (ac::request(kAsks[i].kind)) s.requests[i].hold(window, on, nullptr);
        else s.inputs[i].hold(window, on, nullptr);
    }
}

// 3.0.18-beta.156 (the owner: how many can be carried counted ahead, potions by weight): a stack taken into the bag
// (the count's purpose 6) - how many of it the bag's weight takes: the thing by the game mode's drag (its place
// +0x330) in the storage or the cart, its weight the item DB's (the reference pack); -1 unknown
int fitNow(uint32_t mode, uint32_t purpose) {
    if (!mode || purpose != 6) return -1;
    const int place = int(read32(mode + kDragPlace));
    int id = storagewin::idAtPlace(place);
    if (!id) id = cartwin::idAtPlace(place);
    const auto refs = reference::index();
    if (!id || !refs) return -1;
    const auto it = refs->items.find(id);
    charstatus::Status st;
    if (it == refs->items.end() || !readOwnStatus(st)) return -1;
    return weightfit::fits(st.weight, st.weightMost, it->second.weight);
}

// How many of the stack at most: it whole, or as many as go in by the weight (`fit`, -1 not known)
struct Most {
    int stack = 0, fit = -1;
    int now() const { return fit >= 0 && fit < stack ? fit : stack; }
};
Most mostOf(uint32_t count) {
    const uint32_t mode = gamemode::now();
    return mode ? Most{int(read32(mode + kDragCount)), fitNow(mode, read32(count + kCountFor))} : Most{};
}

Text countTitle(uint32_t purpose) {
    switch (purpose) {
        case 0: return Text::CountDrop;
        case 1: return Text::CountBuy;
        case 2:
        case 3:
        case 4: return Text::CountSell;
        case 5: return Text::CountTrade;
        case 6: return Text::CountBag;
        case 7: return Text::CountStorage;
        case 8: return Text::CountCart;
        case 9:
        case 10: return Text::CountShop;
        case 0xB: return Text::CountUnbuy;
        case 0xC: return Text::CountToBuy;
        case 0xD: return Text::CountMail;
        default: return Text::CountTitle;
    }
}

// 3.0.11-beta.155: a count given up - the game's drag ended (its mode's 0x13) and its window hidden, as nothing taken
void cancelCount(State& s) {
    gamemode::tell(kEndDragMsg);
    reinterpret_cast<ShowFn>(uintptr_t(kShowWindow))(gamewnd::kManager, kCountWindow, 0);
    if (s.told++ < 30) LOG_INFO("asks: the game's «how many» given up - its drag ended, its window hidden");
}

// 3.0.15-beta.7 (a player: «можно убрати щоб сразу 9209 само ставилось ... приходиться стирать в ручну 9209 кожен
// раз»): the game's count field set - emptied as the card shows, the most put back when OK finds it empty
void setCount(uint32_t window, const std::string& text) { gameedit::set(read32(window + kEdit), text); }

// 3.0.24-beta.7: the own count ended - chosen (`n` > 0) or given up
void endOwn(State& s, int n) {
    const std::function<void(int)> done = std::move(s.own->done);
    s.own.reset();
    if (s.told++ < 30) LOG_INFO("asks: our «how many» - %s", n > 0 ? std::to_string(n).c_str() : "given up");
    if (n > 0 && done) done(n);
}

// 3.0.11-beta.155: a count's quick choice - the game's field set to it and its OK pressed
void takeQuick(State& s, int value) {
    if (s.own) return endOwn(s, std::clamp(value, 0, s.own->most));  // 3.0.24-beta.7
    const uint32_t window = kCount.now();
    if (!window) return;
    setCount(window, std::to_string(value));
    if (s.told++ < 30) LOG_INFO("asks: the game's «how many» - %d chosen, its OK", value);
    gamewnd::press(window, kOk);
}

// 3.0.27-beta.4 (the owner 15.12: «делай на своих пакетах»): an alliance answered by our own 0x0172 to the asker the
// game's window keeps (0x0171's), the window then deleted by its manager, as its own buttons do
void answerAlliance(const State& s, uint32_t window, bool yes) {
    const uint32_t kept = read32(window + kAllianceAsker), asker = kept ? kept : s.allianceAsker;
    const bool sent = asker && uapad::runtime::healthy() &&
                      uapad::runtime::sendPacket(guildtabs::allianceAnswer(asker, yes));
    const bool gone = gamewnd::remove(kAllianceWindow);
    LOG_INFO("asks: a guild's alliance %s - %s, the game's window %s", yes ? "accepted" : "declined",
             sent ? "0x0172 sent" : "not sent", gone ? "deleted" : "not deleted");
}

// Its button pressed: the game's window's own (message 6, 0x76 or 0x77) - the game does the rest
void press(State& s, ac::Button b) {
    const bool refused = ac::refuses(b);
    if (s.own) return endOwn(s, refused ? 0 : s.own->chosen());  // 3.0.24-beta.7
    if (s.kind == ac::Kind::Count && s.shown) {  // 3.0.11-beta.155: OK its own, cancel ours (it has none)
        const uint32_t window = kCount.now();
        if (!window) return;
        if (refused) return cancelCount(s);
        if (s.typed.text.empty() && s.most > 0) setCount(window, std::to_string(s.most));  // 3.0.15-beta.7
        if (s.told++ < 30) LOG_INFO("asks: the game's «how many» - typed, OK (0x76)");
        gamewnd::press(window, kOk);
        return;
    }
    const GameAsk* const ask = asked();
    if (!ask) return;
    const uint32_t window = ask->window.now();
    if (ask->kind == ac::Kind::Alliance) return answerAlliance(s, window, !refused);
    if (s.told++ < 30)
        LOG_INFO("asks: %s - %s (the game's button 0x%X)", ask->name,
                 refused                        ? "declined"
                 : b == ac::Button::Accept ? "accepted"
                                           : "typed, OK",
                 unsigned(ac::gameButton(b)));
    gamewnd::press(window, ac::gameButton(b));
}

// What the card says and has in its field: of the game's window `ask`, of its «how many» (null), of ours
void fill(State& s, const GameAsk* ask) {
    const bool count = s.kind == ac::Kind::Count, input = ac::input(s.kind);
    std::string title, message;
    s.typed = {};
    if (s.own) {  // 3.0.24-beta.7: its own words and field; .22: «у склад влізе 87»
        s.most = s.own->most;
        title = s.own->title;
        message = s.own->limit.empty() ? settings::fmt(say(Text::CountHint), {std::to_string(s.most)}) : s.own->limit;
        s.typed.text = s.own->field;
    } else if (count) {  // 3.0.11-beta.155: what for, the most; 3.0.18-beta.156: by the weight
        const Most most = mostOf(s.window);
        s.most = most.now();
        title = say(countTitle(read32(s.window + kCountFor)));
        const std::string stack = std::to_string(most.stack);
        message = s.most < most.stack ? settings::fmt(say(Text::CountFits), {std::to_string(s.most), stack})
                                      : settings::fmt(say(Text::CountHint), {stack});
    } else {
        const Named& n = s.names[size_t(s.kind)];
        const bool known = !n.name.empty() && GetTickCount64() - n.at < kNameMs;
        title = say(ask->title);
        message = known ? settings::fmt(say(ask->named), {utf8Of(widened(n.name, s.codePage))}) : say(ask->any);
    }
    if (input && !s.own) s.typed = gameedit::read(read32(s.window + kEdit), s.codePage);
    uikit::put(s.live.doc, "buttons", s.buttons, askButtons(s.kind, uapad::runtime::navLook().shown));
    // 3.0.24-beta.22 (the spec's «Скільки штук»: «кнопки 1 / 10 / половина / усе»); ten since 3.0.15-beta.7 (a player:
    // «там де 1 шт зробити десятки 10»)
    std::vector<Rml::String> quick;
    if (count) quick = {"1", "10", say(Text::CountHalf), say(Text::CountAll)};
    uikit::put(s.live.doc, "quick", s.quick, std::move(quick));
    uikit::Values(s.live.doc)(s.title, title)(s.message, message)(s.field, s.typed.text)(s.input, input);
    if (s.caret.renew(input ? &s.typed : nullptr, GetTickCount64())) gameedit::dirty(s.live.doc);
}

}  // namespace

void packet(const packets::Event& e) {
    State& s = state();
    const auto named = [&s](ac::Kind kind, const std::string& name) {
        s.names[size_t(kind)] = Named{name, GetTickCount64()};
    };
    if (const auto* t = std::get_if<packets::TradeRequest>(&e)) named(ac::Kind::Trade, t->from);
    else if (const auto* p = std::get_if<packets::PartyInvite>(&e)) named(ac::Kind::Party, p->party);
    else if (const auto* g = std::get_if<packets::GuildInvite>(&e)) named(ac::Kind::Guild, g->guild);
    else if (const auto* f = std::get_if<packets::FriendRequest>(&e)) named(ac::Kind::Friend, f->from);
    else if (const auto* a = std::get_if<packets::AllianceAsk>(&e)) {  // 3.0.27-beta.4
        named(ac::Kind::Alliance, a->guild);
        s.allianceAsker = a->account;
    }
}

void frame(HWND game, bool on, bool counts, unsigned codePage, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.codePage = codePage;
    s.turn(on, "asks: [interface] asks");
    if (counts != s.counts) {
        s.counts = counts;
        LOG_INFO("asks: [interface] counts = %d", counts ? 1 : 0);
    }
    s.make("ask", kLive, [&s](Rml::DataModelConstructor& m) {
        uikit::rows<AskButton>(m, "label", &AskButton::label, "key", &AskButton::key, "main", &AskButton::main);
        m.RegisterArray<std::vector<Rml::String>>();
        m.Bind("buttons", &s.buttons);
        m.Bind("quick", &s.quick);
        m.Bind("title", &s.title);
        m.Bind("message", &s.message);
        m.Bind("field", &s.field);
        m.Bind("input", &s.input);
        gameedit::bind(m, s.caret);
        uikit::on(m, "ask_press", [&s](int i) {
            const std::vector<ac::Button> bs = ac::buttons(s.kind);
            if (i >= 0 && i < int(bs.size())) press(s, bs[size_t(i)]);
        });
        uikit::on(m, "ask_quick", [&s](int i) {
            if (s.kind == ac::Kind::Count && i >= 0 && i < ac::kQuicks)
                takeQuick(s, ac::quickValue(ac::Quick(i), s.most));
        });
    });
    const bool world = inGameWorld();
    const uint32_t count = world ? kCount.now() : 0;  // made once: there whether shown or not
    if (world) {
        hold(s, on);
        s.counter.hold(count, counts, nullptr);
    } else if (s.own) {
        endOwn(s, 0);  // out of the world: given up
    }
    // The driver's own count over any of the game's (3.0.24-beta.7), its «how many» after its small windows
    const GameAsk* const ask = world && on && !s.own ? asked() : nullptr;
    const bool counted = !ask && !s.own && counts && count && read32(count + gamewnd::kShown);
    if (!s.open(s.own || ask || counted, game, k, targetWidth, targetHeight)) return;
    const uint32_t window = ask ? ask->window.now() : counted ? count : 0;
    const ac::Kind kind = ask ? ask->kind : ac::Kind::Count;
    if (s.fresh || window != s.window || kind != s.kind) {
        if (s.told++ < 30)
            LOG_INFO("asks: %s - the new card shows it", ask ? ask->name : counted ? "the game's «how many»" : "ours");
        if (counted) setCount(count, "");  // 3.0.15-beta.7: typed from empty
    }
    s.window = window;
    s.kind = kind;
    fill(s, ask);
    s.put([&s](int w, int h) { return cardplace::box(w, h, s.targetW, s.targetH); }, ".btn");
}

bool key(UINT m, WPARAM wp, LPARAM) {
    State& s = state();
    if (s.own && s.shown) {  // 3.0.24-beta.7: our own field takes the keys
        std::string& field = s.own->field;
        if (m == WM_CHAR) {
            if (wp >= '0' && wp <= '9' && field.size() < 6) field += char(wp);
            return true;  // any letter: not into the chat behind
        }
        if (m != WM_KEYDOWN) return false;
        if (wp == VK_BACK && !field.empty()) field.pop_back();
        else if (wp == VK_RETURN) endOwn(s, s.own->chosen());
        else if (wp == VK_ESCAPE) endOwn(s, 0);
        else return false;
        return true;
    }
    if (!s.shown || s.kind != ac::Kind::Count || m != WM_KEYDOWN || wp != VK_RETURN) return false;
    const uint32_t window = kCount.now(), edit = window ? read32(window + kEdit) : 0;
    if (!edit) return false;
    // the game's field as it is now (the card's copy is the last frame's: digits typed since would be lost)
    const std::string most = ac::onEnter(gameedit::raw(edit), s.most);
    if (most.empty()) return false;
    setCount(window, most);
    if (s.told++ < 30)
        LOG_INFO("asks: the game's «how many» - Enter on its empty field, the most %s put in", most.c_str());
    return false;  // its own Enter: its OK takes the field
}

bool countAll() {
    const uint32_t window = kCount.now();
    if (!window) return false;
    const Most most = mostOf(window);
    if (most.fit == 0) {  // nothing more goes in: the game's «how many» given up
        cancelCount(state());
        return true;
    }
    if (most.now() <= 0) return false;
    setCount(window, std::to_string(most.now()));
    gamewnd::press(window, kOk);
    return true;
}

void askCount(const std::string& title, int most, std::function<void(int)> done, const std::string& limit) {
    State& s = state();
    if (s.own) endOwn(s, 0);  // one at a time: the one before given up
    if (most > 0) s.own = OwnCount{title, limit, most, std::move(done), ""};
}

bool asking() {
    const State& s = state();
    return s.shown && (ac::request(s.kind) || s.kind == ac::Kind::Count);
}

bool close() {
    if (!asking()) return false;
    State& s = state();
    press(s, s.kind == ac::Kind::Count ? ac::Button::Cancel : ac::Button::Decline);
    return true;
}

void beforeGameDraw() {
    State& s = state();
    if (!inGameWorld()) return;
    if (s.counts) s.counter.hold(kCount.now(), true, nullptr);
    if (s.on) hold(s, true);
}

void padCommand(PadCommand c) {
    if (!asking()) return;
    State& s = state();
    if (s.kind == ac::Kind::Count)  // 3.0.11-beta.155: A the count the field has (the most at first), B gives up
        press(s, c == PadCommand::Accept ? ac::Button::Ok : ac::Button::Cancel);
    else
        press(s, c == PadCommand::Accept ? ac::Button::Accept : ac::Button::Decline);
}

LiveCard& card() { return state(); }

}  // namespace uagfx::win::askcardwin
