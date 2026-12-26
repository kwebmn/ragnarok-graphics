#include "win/room_window.hpp"

#include <windowsx.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "core/room_card.hpp"
#include "core/settings/strings.hpp"
#include "core/ui_style.hpp"
#include "core/window_stack.hpp"
#include "pad/win/game_window.hpp"
#include "win/char_block.hpp"
#include "win/chat_window.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/game_edit.hpp"
#include "win/game_memory.hpp"
#include "win/log.hpp"
#include "win/real_ddraw.hpp"
#include "win/talk_rows.hpp"
#include "win/uaui.hpp"
#include "win/ui_live.hpp"
#include "win/ui_sheet.hpp"
#include "win/window_input.hpp"
#include "win/window_shadow.hpp"
#include "win/window_stack.hpp"
#include "win/words.hpp"
// after win/uaui.hpp (its RmlUi)
#include "uikit/talk_log.hpp"

namespace uagfx::win::roomwin {
namespace {

namespace rc = uagfx::roomcard;
using uapad::gamewindow::Blocker;

// uaRO.exe's: the room window (where the manager keeps it, its class's vtable, its SendMsg; its place, title, open
// flag, count, places, edit, list boxes - their words' and colours' firsts and pasts); an edit's words, the manager's
// keys and SetFocus; the game mode (its messages: 0x34 kick, 0x33 the owner; its room's settings at + 0x394);
// MakeWindow; the manager's «add a friend»
constexpr uint32_t kWindowMgr = 0x727ED8, kRoomAt = kWindowMgr + 0x104, kRoomClass = 0x697E10, kRoomSend = 0x460DD0;
constexpr uint32_t kSendMsgSlot = 0x94, kRect = 0x14, kWidth = 0x1C, kTitle = 0x64, kOpen = 0x80, kCount = 0x84;
constexpr uint32_t kLimit = 0x88;
constexpr uint32_t kEdit = 0x94, kLinesBox = 0x98, kMembersBox = 0x9C, kWords = 0x58, kColours = 0x94;
constexpr uint32_t kFocus = kWindowMgr + 0x6C, kSetFocus = 0x4CE510;
constexpr uint32_t kModeNow = 0x74B57C, kModeMsgSlot = 0x14, kModeMsg = 0x5707D0, kRoomSetup = 0x394;
constexpr uint32_t kMakeWindow = 0x4D42D0, kAddFriend = 0x4CEC50;
constexpr int kButtonMsg = 6, kLeave = 0x87, kKick = 0x34, kGiveOwner = 0x33, kSetupWindow = 0x1E, kSetupMsg = 0x22;
constexpr uint32_t kOwnerColour = 0x808000;
constexpr uint32_t kCard = 0x10141C, kText = 0xEEF2F8;
constexpr int kAway = -4000, kMostMembers = 32;
using ModeMsgFn = int(__attribute__((thiscall)) *)(uint32_t mode, int msg, int a, int b, int c);
using SetFocusFn = void(__attribute__((thiscall)) *)(uint32_t manager, uint32_t control);
using MakeFn = uint32_t(__attribute__((thiscall)) *)(uint32_t manager, int id);
using FriendFn = void(__attribute__((thiscall)) *)(uint32_t manager, const char* name);

// 3.0.18-beta.87 (live windows, group 2): the chat room a live window - its lines and members in flex columns,
// the game's line typed. 3.0.27-beta.85 (F204, F205): the whole talk, read back by the wheel (uikit/talk_log), in
// colours made for our ground - before, its last fourteen rows in those of the game's white window
const char* kLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw roomw" data-style-background-color="ground">
<div class="head"><span class="title">{{title}}</span><span class="count">{{count}} · {{state}}</span></div>
<span class="x ctl" data-event-click="rm_act(8, 0)"><span class="cxa"></span><span class="cxb"></span></span>
<div class="cols"><div class="left"><div class="talk"><ua-log id="talk" class="lines"><div class="line"
  data-for="l : talk" data-style-color="l.colour">{{l.text}}</div></ua-log>
<div class="newer ctl" data-if="talk_newer != ''" data-event-click="talk_end()">{{talk_newer}}</div></div>
<ua-field class="field ctl" data-class-typing="focus" data-attr-caret="caret_at" data-attr-anchor="caret_from"
  data-event-click="rm_act(2, 0)">{{input}}<span class="caret" data-if="focus"
  data-class-off="!caret"></span></ua-field></div>
<div class="right"><div class="lbl">{{members_word}}</div>
<div data-for="m, i : members"><div class="row ctl" data-class-on="i == chosen" data-event-click="rm_act(1, i)"
  data-event-dblclick="rm_whisper(i)" data-event-mousedown="rm_down(i)">{{m.name}}<span class="crown"
  data-if="m.owner"></span></div>
<div class="acts" data-if="i == chosen"><span class="chip ctl" data-if="!m.self"
  data-event-click="rm_whisper(i)">{{whisper}}</span><span class="chip ctl" data-if="mine && !m.self"
  data-event-click="rm_act(5, 0)">{{kick}}</span><span class="chip ctl" data-if="mine && !m.self"
  data-event-click="rm_act(6, 0)">{{owner}}</span><span class="chip ctl" data-if="!m.self"
  data-event-click="rm_act(7, 0)">{{friend_add}}</span></div></div>
<div class="btns"><div class="btn ctl" data-if="mine" data-event-click="rm_act(3, 0)">{{setup}}</div><div
  class="btn ctl" data-event-click="rm_act(4, 0)">{{leave}}</div></div></div></div>
<div id="ring" class="ring"></div>
</body></rml>)RML";
struct RoomMemberView {
    Rml::String name;
    bool owner = false, self = false;  // 3.0.18-beta.147: one's own row (no whisper to oneself)
};

struct State {
    uilive::Window live;  // 3.0.18-beta.81
    uikit::TalkView talk;
    talk::Reader reader;
    bool another = false;  // the room is another one since the last frame of the card
    std::vector<RoomMemberView> memberViews;
    Rml::String title, countText, stateText, input, membersWord, kick, owner, friendAdd, setup, leave;
    Rml::String whisperWord;  // 3.0.18-beta.147
    Rml::String ground = "#10141cf0";
    bool focusOn = false, mineOn = false;
    gamefield::Field typed;  // 3.0.27-beta.84 (F202): the field that has the keys, as the game has it, and its caret
    gamefield::Caret caret;
    int chosen = -1;
    WindowShadow shadow;
    bool on = false, shown = false, moved = false;
    unsigned codePage = 0;
    float k = 0, scale = 1;
    int targetW = 0, targetH = 0, oldX = 0;
    uint32_t window = 0;
    std::vector<uint32_t> names;  // the members' words in the game's memory (its own strings), as the card lists them
    rc::Card card;
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

uint32_t gameRoom() {
    const uint32_t w = read32(kRoomAt);
    return w && read32(w) == kRoomClass && read32(kRoomClass + kSendMsgSlot) == kRoomSend ? w : 0;
}

std::string text(const State& s, uint32_t at) {
    char buf[128] = {};
    if (!at || !readGame(at, buf, sizeof buf - 1)) return "";
    buf[sizeof buf - 1] = 0;
    return utf8Of(widened(buf, s.codePage));
}

// The game's window out of sight while the card shows (its place kept; one opened at the place this left - the game
// keeps its rooms' place - put back where it can be seen)
void hold(State& s, uint32_t window, bool on) {
    if (!window) {
        s.moved = false;
        return;
    }
    const int32_t x = int32_t(read32(window + kRect));
    if (on && x != kAway) {
        s.oldX = x;
        write32(window + kRect, uint32_t(kAway));
        if (!s.moved) LOG_INFO("chat rooms: the game's room window off the screen for the new card (its line keeps the "
                               "keys)");
        s.moved = true;
    } else if (!on && (s.moved || x == kAway)) {
        write32(window + kRect, uint32_t(s.moved && s.oldX != kAway ? s.oldX : 40));
        s.moved = false;
    }
}

// The members' list box: its words (and colours) - the game's strings' addresses kept for the members' actions
void readBox(uint32_t box, size_t most, std::vector<uint32_t>& words, std::vector<uint32_t>& colours) {
    words.clear();
    colours.clear();
    if (!box) return;
    const uint32_t from = read32(box + kWords), past = read32(box + kWords + 4);
    if (from && past > from && (past - from) / 16 <= 4096) {
        uint32_t first = from;
        if ((past - from) / 16 > most) first = past - uint32_t(most) * 16;
        for (uint32_t at = first; at < past; at += 16) words.push_back(read32(at + 4));
    }
    const uint32_t cf = read32(box + kColours), cp = read32(box + kColours + 4);
    if (cf && cp > cf && (cp - cf) / 4 <= 4096) {
        const size_t all = (cp - cf) / 4, skip = all > words.size() ? all - words.size() : 0;
        for (uint32_t at = cf + uint32_t(skip) * 4; at < cp; at += 4) colours.push_back(read32(at));
    }
}

void readCard(State& s, uint32_t window) {
    rc::Card& c = s.card;
    c.title = text(s, read32(window + kTitle));
    c.open = read32(window + kOpen) != 0;
    c.count = int(read32(window + kCount));
    c.limit = int(read32(window + kLimit));
    std::vector<uint32_t> colours;
    readBox(read32(window + kMembersBox), kMostMembers, s.names, colours);
    c.members.clear();
    const std::string me = utf8Of(widened(readOwnName(), s.codePage));
    c.mine = false;
    for (size_t i = 0; i < s.names.size(); ++i) {
        const bool owner = i < colours.size() && colours[i] == kOwnerColour;
        c.members.push_back(rc::Member{text(s, s.names[i]), owner});
        if (owner && !me.empty() && c.members.back().name == me) c.mine = true;
    }
    if (c.chosen >= int(c.members.size())) c.chosen = -1;
    const uint32_t edit = read32(window + kEdit);
    s.typed = gameedit::read(edit, s.codePage);
    c.input = s.typed.text;
    c.focus = edit && read32(kFocus) == edit;
}

rc::Texts texts() {
    rc::Texts t;
    t.open = say(settings::Text::RoomOpen);
    t.locked = say(settings::Text::RoomLocked);
    t.members = say(settings::Text::RoomMembers);
    t.setup = say(settings::Text::RoomSetup);
    t.leave = say(settings::Text::RoomLeave);
    t.kick = say(settings::Text::RoomKick);
    t.owner = say(settings::Text::RoomOwner);
    t.friendAdd = say(settings::Text::RoomFriend);
    return t;
}

void block(const State& s, HWND game) {
    RECT client{};
    int x = 0, y = 0, w = 0, h = 0;
    if (!s.live.box(x, y, w, h) || s.targetW <= 0 || s.targetH <= 0 || !GetClientRect(game, &client)) return;
    const RECT r = clientBox(client, s.targetW, s.targetH, float(x), float(y), float(w), float(h));
    uapad::gamewindow::setBlocked(Blocker::Room, game, &r, false);
}

void hide(State& s) {
    if (s.shown) uapad::gamewindow::setBlocked(Blocker::Room, nullptr, nullptr, false);
    s.shown = false;
}

uint32_t gameMode() {
    const uint32_t mode = read32(kModeNow);
    return mode && read32(read32(mode) + kModeMsgSlot) == kModeMsg ? mode : 0;
}

std::string readOwnNameUtf8(const State& s) { return utf8Of(widened(readOwnName(), s.codePage)); }  // .147

void act(State& s, const rc::Hit& h) {
    const uint32_t w = gameRoom();
    if (!w) return;
    rc::Card& c = s.card;
    const int chosen = c.chosen;
    const uint32_t name = chosen >= 0 && chosen < int(s.names.size()) ? s.names[size_t(chosen)] : 0;
    switch (h.part) {
        case rc::Part::Member: c.chosen = h.index == c.chosen ? -1 : h.index; break;
        case rc::Part::Input: {
            const uint32_t edit = read32(w + kEdit);
            if (edit) reinterpret_cast<SetFocusFn>(uintptr_t(kSetFocus))(kWindowMgr, edit);
            break;
        }
        case rc::Part::Leave:
        case rc::Part::Close:
            if (s.told++ < 30) LOG_INFO("chat rooms: left the room (the window's 0x87)");
            reinterpret_cast<SendMsgFn>(uintptr_t(kRoomSend))(w, 0, kButtonMsg, kLeave, 0, 0);
            break;
        case rc::Part::Setup: {
            const uint32_t mode = gameMode();
            if (!mode || !c.mine) break;
            const uint32_t setup = reinterpret_cast<MakeFn>(uintptr_t(kMakeWindow))(kWindowMgr, kSetupWindow);
            if (!setup) break;
            if (s.told++ < 30) LOG_INFO("chat rooms: the room's settings opened (UI window 0x1E)");
            reinterpret_cast<SendMsgFn>(uintptr_t(read32(read32(setup) + kSendMsgSlot)))(
                setup, 0, kSetupMsg, int(mode + kRoomSetup), 0, 0);
            break;
        }
        case rc::Part::Kick:
        case rc::Part::Owner: {
            const uint32_t mode = gameMode();
            if (!mode || !name || !c.mine) break;
            const bool kick = h.part == rc::Part::Kick;
            if (s.told++ < 30) LOG_INFO("chat rooms: %s", kick ? "a member kicked out" : "the owner given");
            reinterpret_cast<ModeMsgFn>(uintptr_t(kModeMsg))(mode, kick ? kKick : kGiveOwner, int(name), 0, 0);
            c.chosen = -1;
            break;
        }
        case rc::Part::Friend:
            if (!name) break;
            if (s.told++ < 30) LOG_INFO("chat rooms: a member asked to be a friend");
            reinterpret_cast<FriendFn>(uintptr_t(kAddFriend))(kWindowMgr,
                                                              reinterpret_cast<const char*>(uintptr_t(name)));
            c.chosen = -1;
            break;
        case rc::Part::None: break;
    }
}

}  // namespace

static void frameInner(HWND game, bool on, unsigned codePage, double k, int targetWidth,
                       int targetHeight) {
    State& s = state();
    s.codePage = codePage;
    s.on = on;
    const bool world = inGameWorld();
    const uint32_t window = world ? gameRoom() : 0;
    if (world) hold(s, window, on);
    if (window != s.window) {
        s.window = window;
        s.card.chosen = -1;
        s.another = true;
    }
    if (!on || !window || !game || k <= 0 || targetWidth <= 0 || targetHeight <= 0) {
        hide(s);
        return;
    }
    if (!s.shown) LOG_INFO("chat rooms: the game's room window - the new card shows it");
    s.k = float(k);
    s.scale = uistyle::readingScale(k);
    s.targetW = targetWidth;
    s.targetH = targetHeight;
    readCard(s, window);
    s.shown = true;
}

// 3.0.18-beta.81: the live window's model and place
static void liveFrame(State& s) {
    s.live.make("room", kLive, [&](Rml::DataModelConstructor& m) {
        if (auto v = m.RegisterStruct<RoomMemberView>()) {
            v.RegisterMember("name", &RoomMemberView::name);
            v.RegisterMember("self", &RoomMemberView::self);
            v.RegisterMember("owner", &RoomMemberView::owner);
        }
        m.RegisterArray<std::vector<RoomMemberView>>();
        s.talk.bind(m);
        m.Bind("members", &s.memberViews);
        m.Bind("title", &s.title);
        m.Bind("count", &s.countText);
        m.Bind("state", &s.stateText);
        m.Bind("input", &s.input);
        m.Bind("members_word", &s.membersWord);
        m.Bind("kick", &s.kick);
        m.Bind("owner", &s.owner);
        m.Bind("friend_add", &s.friendAdd);
        m.Bind("whisper", &s.whisperWord);
        m.BindEventCallback("rm_down", [](Rml::DataModelHandle, Rml::Event& ev, const Rml::VariantList& a) {
            if (a.empty() || ev.GetParameter<int>("button", 0) != 1) return;  // 3.0.18-beta.147: a right click chooses
            State& st = state();
            st.card.chosen = a[0].Get<int>();
        });
        m.BindEventCallback("rm_whisper", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& a) {
            State& st = state();  // 3.0.18-beta.147: twice on a member, or its whisper chip - the chat's whisper
            const int at = a.empty() ? -1 : a[0].Get<int>();
            if (at < 0 || at >= int(st.card.members.size())) return;
            const std::string name = st.card.members[size_t(at)].name;
            if (name == readOwnNameUtf8(st)) return;
            if (chatwin::whisperTo(name)) LOG_INFO("chat rooms: a whisper to a member");
            st.card.chosen = -1;
        });
        m.Bind("setup", &s.setup);
        m.Bind("leave", &s.leave);
        m.Bind("focus", &s.focusOn);
        gameedit::bind(m, s.caret);
        m.Bind("mine", &s.mineOn);
        m.Bind("chosen", &s.chosen);
        m.Bind("ground", &s.ground);
        m.BindEventCallback("rm_act", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& a) {
            if (a.size() < 2) return;
            rc::Hit h;
            h.part = rc::Part(std::clamp(a[0].Get<int>(), 0, int(rc::Part::Close)));
            h.index = a[1].Get<int>();
            act(state(), h);
        });
    });
    if (!s.live.made()) return;
    const rc::Texts t = texts();
    const rc::Card& c = s.card;
    constexpr auto kGroup = uitheme::Group::Chat;
    std::vector<RoomMemberView> members;
    const std::string own = readOwnNameUtf8(s);
    std::vector<std::string> speakers = {own};
    for (const rc::Member& mb : c.members) {
        members.push_back(RoomMemberView{mb.name, mb.owner, mb.name == own});
        speakers.push_back(mb.name);
    }
    if (s.another) s.another = false, s.reader = talk::Reader{}, uikit::talkToEnd(*s.live.doc.doc());
    if (s.shown && s.window) {
        const std::vector<talk::Line>& said = readTalk(s.reader, read32(s.window + kLinesBox),
                                                       int(read32(s.window + kWidth)), s.codePage, speakers);
        if (s.talk.frame(*s.live.doc.doc(), said, uaui::themed(kCard, kGroup), uaui::themed(kText, kGroup), talkNewer))
            s.live.doc.dirty("talk"), s.live.doc.dirty("talk_newer");
    }
    const Rml::String ground = uisheet::Sheet::ground(kCard, uistyle::window(), kGroup);
    const Rml::String count = std::to_string(c.count) + " / " + std::to_string(c.limit);
    const Rml::String state = c.open ? t.open : t.locked;
    const bool sameMembers = members.size() == s.memberViews.size() &&
                             std::equal(members.begin(), members.end(), s.memberViews.begin(),
                                        [](const RoomMemberView& a, const RoomMemberView& b) {
                                            return a.name == b.name && a.owner == b.owner && a.self == b.self;
                                        });
    if (!sameMembers) s.memberViews = std::move(members), s.live.doc.dirty("members");
    if (c.title != s.title || count != s.countText || state != s.stateText || c.input != s.input ||
        t.members != s.membersWord || t.kick != s.kick || t.owner != s.owner || t.friendAdd != s.friendAdd ||
        t.setup != s.setup || t.leave != s.leave || c.focus != s.focusOn || c.mine != s.mineOn ||
        c.chosen != s.chosen || ground != s.ground) {
        s.title = c.title, s.countText = count, s.stateText = state, s.input = c.input, s.membersWord = t.members;
        s.kick = t.kick, s.owner = t.owner, s.friendAdd = t.friendAdd, s.setup = t.setup, s.leave = t.leave;
        s.whisperWord = say(settings::Text::SocialWhisper);  // 3.0.18-beta.147
        s.focusOn = c.focus, s.mineOn = c.mine, s.chosen = c.chosen, s.ground = ground;
        s.live.doc.dirtyAll();
    }
    if (s.caret.renew(c.focus ? &s.typed : nullptr, GetTickCount64())) gameedit::dirty(s.live.doc);
    const auto place = [&s](int w, int h, int& x, int& y) {
        int bx = 0, by = 0, bw = 0, bh = 0;  // 3.0.24-beta.67: not over the character's block
        if (!charpanel::panelBox(bx, by, bw, bh)) bw = bh = 0;
        const cardplace::At at = rc::place(w, h, bx, by, bw, bh, s.targetW, s.targetH, s.scale);
        x = at.x, y = at.y;
    };
    s.live.frame(s.shown, place, int(winstack::Win::Room), ".row, .chip, .btn, .newer, .field, .x");
}

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    frameInner(game, on, codePage, k, targetWidth, targetHeight);
    State& s = state();
    liveFrame(s);
    if (s.shown) block(s, game);
}

void draw(FrameRecord& record, gpu::Renderer& renderer) {
    State& s = state();
    if (!s.live.shown) return;  // 3.0.18-beta.81
    s.live.draw(s.shadow, record, renderer, s.scale, s.k);
}

bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
    State& s = state();
    if (!s.live.shown || !s.live.mouse(game, m, wp, lp)) return false;  // 3.0.18-beta.81: RmlUi's
    result = 0;
    return true;
}

bool shown() { return state().shown; }

void beforeGameDraw() {
    State& s = state();
    if (s.on && inGameWorld()) hold(s, gameRoom(), true);
}

bool box(int& x, int& y, int& w, int& h) {
    const State& s = state();
    return s.shown && s.live.box(x, y, w, h);
}

}  // namespace uagfx::win::roomwin
