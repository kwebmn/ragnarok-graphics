#include "win/social_card.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "core/friend_ids.hpp"
#include "core/item_packets.hpp"
#include "core/settings/strings.hpp"
#include "core/social_card.hpp"
#include "pad/core/config/bindings.hpp"
#include "pad/win/runtime.hpp"
#include "uikit/social_live.hpp"
#include "win/chat_wheel.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/game_wnd.hpp"
#include "win/item_net.hpp"
#include "win/live_card.hpp"
#include "win/log.hpp"
#include "win/party_marks.hpp"
#include "win/party_panel.hpp"
#include "win/ui_field.hpp"
#include "win/words.hpp"

namespace uagfx::win::socialcardwin {
namespace {

namespace sc = uagfx::socialcard;
namespace ul = uagfx::uikit::social;
using settings::Text;

// uaRO.exe's: the friends and party window - its tab, its list (a node: next +0, valid +8, the name's words +0x18 /
// +0x1C, the map's +0x28 / +0x2C, the role +0x34 - 0 the leader -, offline +0x38) and the chosen row; the party's name
// the game keeps (a char*); its friend request by a name (FUN_004cec50, stdcall: the name's 24 bytes - the packet
// 0x0202, as its own menu over a player sends it: 3.0.18-beta.141)
constexpr gamewnd::Known kSocial{gamewnd::kManager + 0x11C, 0x69BBB4, 0x4C2250};
constexpr uint32_t kTab = 0xC0, kList = 0xA4, kChosen = 0xAC, kPartyName = 0x772D88, kAddFriend = 0x4CEC50;
constexpr size_t kMostNodes = 100;
using AddFriendFn = void(__attribute__((stdcall)) *)(const char* name24);

struct State : LiveCard {
    State() : LiveCard(winstack::Win::Social) {}
    gamewnd::Hidden game;
    uint32_t held = 0;  // 3.0.24-beta.55: the game's window as it was last hidden - it and its tab (sc::keyAgain)
    int heldTab = -1;
    ul::Model mv;              // 3.0.18-beta.141: the live window's model (uikit/social_live)
    uikit::Opened menuOpened;  // 3.0.27-beta.86: a person's menu brought into the list's sight
    uaui::Pictures faces;
    std::vector<sc::Entry> entries;
    std::vector<int> rowEntry;        // a shown row's entry (the friends online first)
    std::vector<sc::Item> menuItems;  // the open menu's
    std::string partyName;
    sc::Tab tab = sc::Tab::Friends;
    int padRow = -1;  // 3.0.18-beta.141: the controller's (of the rows shown, in their order)
    unsigned codePage = 0;
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

// 3.0.24-beta.55 (the audit 28.11, C6): true - the game's key pressed again (sc::keyAgain): the window to close
bool hold(State& s, uint32_t window, bool on) {
    const bool seen = on && window && read32(window + gamewnd::kShown) != 0;
    const int tab = window ? int(read32(window + kTab)) : -1;
    if (sc::keyAgain(window && s.held == window, seen, tab, s.heldTab)) return true;
    if (seen) s.held = window;
    if (!on || !window) s.held = 0;
    s.heldTab = tab;
    s.game.hold(window, on, "social: the game's friends and party window");
    return false;
}

std::string words(uint32_t ptr, uint32_t len) {
    if (!ptr || !len || len > 64) return "";
    char buf[65] = {};
    return readGame(ptr, buf, len) ? std::string(buf, len) : "";
}

std::vector<sc::Entry> readList(const State& s, uint32_t window) {
    std::vector<sc::Entry> out;
    const std::string own = readOwnName();
    const uint32_t head = read32(window + kList);
    if (!head) return out;
    uint32_t node = read32(head);
    for (size_t n = 0; node && node != head && n < kMostNodes; ++n, node = read32(node)) {
        uint32_t f[16];
        if (!readGame(node, f, sizeof f)) break;
        sc::Entry e;
        const std::string name = words(f[6], f[7]);
        std::string map = words(f[10], f[11]);
        for (const char* ext : {".gat", ".rsw"})  // 3.0.11-beta.270 (the tester: «pay_dun01.rsw»): the .rsw too
            if (map.size() > 4 && map.compare(map.size() - 4, 4, ext) == 0) map.resize(map.size() - 4);
        e.name = utf8Of(widened(name, s.codePage));
        e.map = utf8Of(widened(map, s.codePage));
        e.leader = s.tab == sc::Tab::Party && f[13] == 0;
        e.online = f[14] == 0;
        e.self = !own.empty() && name == own;
        out.push_back(std::move(e));
    }
    return out;
}

void send(State& s, int id, int b, const char* what) {
    const uint32_t window = kSocial.now();
    if (!window) return;
    if (s.told++ < 40) LOG_INFO("social: %s - the window's 0x%X", what, unsigned(id));
    gamewnd::press(window, id, b);
}
void send(State& s, sc::Action a, const char* what) { send(s, sc::gameButton(a), 0, what); }

void choose(State& s, int entry) {
    const uint32_t window = kSocial.now();
    if (window && entry >= 0 && entry < int(s.entries.size())) write32(window + kChosen, uint32_t(entry));
}

// A shown row's person; null: no such row
const sc::Entry* personAt(const State& s, int row) {
    return row >= 0 && row < int(s.rowEntry.size()) ? &s.entries[size_t(s.rowEntry[size_t(row)])] : nullptr;
}

bool leading(const State& s) {
    for (const sc::Entry& e : s.entries)
        if (e.self) return e.leader;
    return false;
}

const partywin::Person* memberOf(const std::vector<partywin::Person>& people, const std::string& name) {
    for (const partywin::Person& p : people)
        if (p.name == name) return &p;
    return nullptr;
}

bool askFriend(const State& s, const std::string& utf8) {  // false: no such name
    std::string name = narrowed(widened(utf8, CP_UTF8), s.codePage);
    while (!name.empty() && name.back() == ' ') name.pop_back();
    while (!name.empty() && name.front() == ' ') name.erase(0, 1);
    if (name.empty() || name.size() > 23) return false;
    char buf[24] = {};
    std::memcpy(buf, name.data(), name.size());
    reinterpret_cast<AddFriendFn>(uintptr_t(kAddFriend))(buf);
    LOG_INFO("social: a friend request to %s (the game's 0x0202)", utf8.c_str());
    return true;
}

// 3.0.24-beta.32 (the server's 0x02c4 handler of 27.11): a player asked into the party by name - our own packet; the
// server's answers the game's (0x00fd) or its own line («Character '…' is not online.», the chat's words)
bool inviteByName(const State& s, const std::string& utf8) {
    const itempackets::Bytes b = itempackets::partyInviteByName(narrowed(widened(utf8, CP_UTF8), s.codePage));
    if (b.empty()) return false;
    const bool sent = itemnet::sendOwn(b);
    LOG_INFO("social: %s asked into the party by name (our own packet 0x02c4) - %s", utf8.c_str(),
             sent ? "sent" : "not sent (no connection)");
    return sent;
}

// 3.0.24-beta.27 (built in 3.0.26-beta.31; the spec's «Група»: «Запросити»): the friends'
// accounts from the server's list (core/friend_ids) - a friend in the game, not of our party, may be invited
friendids::Ids g_friends;

uint32_t friendAccount(const State& s, const std::string& utf8Name) {
    return g_friends.accountOf(narrowed(utf8Wide(utf8Name), s.codePage));
}

bool invitable(const State& s, const sc::Entry& e) {
    if (s.tab != sc::Tab::Friends || e.self) return false;
    const uint32_t account = friendAccount(s, e.name);
    return account != 0 && friendids::canInvite(!s.partyName.empty(), e.online, partywin::inParty(account));
}

void setMenu(State& s, int row, int focus = 0) {
    uikit::put(s.live.doc, "menu_row", s.mv.menuRow, row);
    uikit::put(s.live.doc, "menu_focus", s.mv.menuFocus, focus);
}
void closeMenu(State& s) {
    s.menuItems.clear();
    setMenu(s, -1);
}

void openMenu(State& s, int row) {
    const sc::Entry* const e = personAt(s, row);
    if (!e) return;
    choose(s, s.rowEntry[size_t(row)]);
    const std::vector<partywin::Person> people = partywin::people();
    const partywin::Person* p = memberOf(people, e->name);
    const bool elsewhere = p ? !p->where.empty() : (!e->map.empty() && e->map != readGameMap());
    // 3.0.27-beta.10 (#292): «Не показувати мітки цього гравця» / «Показувати …» while the party's marks are on
    const int marks = partymarkswin::on() ? (partymarkswin::hidden(e->name) ? 2 : 1) : 0;
    s.menuItems = sc::menu(s.tab, *e, leading(s), elsewhere, invitable(s, *e), marks);  // .27: «Запросити»
    setMenu(s, s.menuItems.empty() ? -1 : row);
}

void doItem(State& s, int row, sc::Item item) {
    const sc::Entry* const e = personAt(s, row);
    if (!e) return;
    const std::string name = e->name;
    choose(s, s.rowEntry[size_t(row)]);
    switch (item) {
        case sc::Item::Whisper: send(s, sc::Action::Whisper, "whisper (its menu)"); break;
        case sc::Item::Expel:
        case sc::Item::RemoveFriend: send(s, sc::Action::Remove, "remove (the game asks)"); break;
        case sc::Item::Leave:  // the game leaves only with one's own row chosen: a menu of one's own has it alone
            send(s, sc::Action::Leave, "leave (the game asks)");
            break;
        case sc::Item::AddFriend: askFriend(s, name); break;
        case sc::Item::Route:
            if (!partywin::routeTo(name)) LOG_INFO("social: no way to %s known", name.c_str());
            break;
        case sc::Item::CopyName: uifield::setClipboard(name); break;
        case sc::Item::HideMarks: partymarkswin::hide(name, true); break;  // 3.0.27-beta.10 (#292)
        case sc::Item::ShowMarks: partymarkswin::hide(name, false); break;
        case sc::Item::Invite: {  // 3.0.24-beta.27: our own packet 0x00fc; the server's answer the game shows
            const uint32_t account = friendAccount(s, name);
            const bool sent = account && itemnet::sendOwn(itempackets::partyInvite(account));
            LOG_INFO("social: %s asked into the party by our own packet 0x00fc - %s", name.c_str(),
                     sent ? "sent" : account ? "not sent (no connection)" : "no account known");
            break;
        }
    }
    closeMenu(s);
}

void showTab(State& s, sc::Tab tab) {
    closeMenu(s);
    if (tab != s.tab)
        send(s, sc::kTabMsg, sc::tabParam(tab), tab == sc::Tab::Party ? "the party's tab" : "the friends' tab");
}

Rml::String itemWord(sc::Item i) {
    switch (i) {
        case sc::Item::Whisper: return say(Text::SocialWhisper);
        case sc::Item::Expel: return say(Text::SocialExpel);
        case sc::Item::Leave: return say(Text::SocialLeave);
        case sc::Item::RemoveFriend: return say(Text::SocialDelete);
        case sc::Item::AddFriend: return say(Text::SocialAddFriend);
        case sc::Item::Route: return say(Text::SocialRoute);
        case sc::Item::CopyName: return say(Text::SocialCopy);
        case sc::Item::Invite: return say(Text::SocialInvite);        // 3.0.24-beta.27
        case sc::Item::HideMarks: return say(Text::SocialHideMarks);  // 3.0.27-beta.10 (#292)
        case sc::Item::ShowMarks: return say(Text::SocialShowMarks);
    }
    return "";
}

// A row's quick buttons (shown on hover): the whisper and the leader's expel - one's own row: leave
constexpr sc::Item kNone = sc::Item::CopyName;
std::array<sc::Item, 2> quickOf(const State& s, const sc::Entry& e) {
    std::array<sc::Item, 2> q{kNone, kNone};
    if (e.self) {
        if (s.tab == sc::Tab::Party) q[0] = sc::Item::Leave;
        return q;
    }
    if (e.online) q[0] = sc::Item::Whisper;
    if (invitable(s, e)) q[1] = sc::Item::Invite;  // 3.0.24-beta.27
    if (s.tab == sc::Tab::Party && leading(s)) (q[0] == kNone ? q[0] : q[1]) = sc::Item::Expel;
    return q;
}

ul::RowV rowOf(State& s, int entry, const std::vector<partywin::Person>& people) {
    const sc::Entry& e = s.entries[size_t(entry)];
    ul::RowV v;
    v.idx = entry;
    v.name = e.name;
    v.online = e.online;
    v.leader = e.leader;
    const std::wstring wide = widened(e.name, CP_UTF8);
    v.letter = wide.empty() ? "?" : utf8Of(wide.substr(0, 1));
    v.where = e.online ? e.map : say(Text::SocialOffline);
    if (const partywin::Person* p = memberOf(people, e.name)) {
        v.job = p->job;
        v.dead = p->dead && p->online;
        if (p->online && p->where.empty()) {
            v.hp = p->dead ? 0 : p->percent;
            v.where = p->cells >= 0 ? settings::fmt(say(Text::SocialNearCells), {std::to_string(p->cells)})
                                    : say(Text::SocialNear);
        } else if (p->online) {
            v.where = p->where;
        }
        if (v.dead) v.where = say(Text::SocialDeadNow);
        v.face = s.faces.of(p->face);
    }
    const std::array<sc::Item, 2> q = quickOf(s, e);
    v.q0 = q[0] == kNone ? "" : itemWord(q[0]);
    v.q1 = q[1] == kNone ? "" : itemWord(q[1]);
    return v;
}

// The game's window as it is now, in the markup's words
void fill(State& s, uint32_t window) {
    const bool party = s.tab == sc::Tab::Party, inParty = !s.partyName.empty();
    const bool padNow = uapad::runtime::navLook().shown;
    ul::Model& v = s.mv;
    const std::vector<partywin::Person> people = party ? partywin::people() : std::vector<partywin::Person>{};
    s.rowEntry = sc::order(s.entries, s.tab);
    std::vector<ul::RowV> rows;
    for (const int at : s.rowEntry) rows.push_back(rowOf(s, at, people));
    uikit::put(s.live.doc, "rows", v.rows, std::move(rows));
    if (v.menuRow >= int(v.rows.size())) closeMenu(s);
    std::vector<Rml::String> menu;
    for (const sc::Item i : s.menuItems) menu.push_back(itemWord(i));
    uikit::put(s.live.doc, "menu", v.menu, std::move(menu));
    const int chosen = int32_t(read32(window + kChosen));
    uikit::put(s.live.doc, "selected", v.selected, chosen < int(s.entries.size()) ? chosen : -1);
    const Rml::String count = s.rowEntry.empty() || (party && !inParty)
                                  ? ""
                                  : settings::fmt(say(Text::SocialOnline),
                                                  {std::to_string(sc::onlineCount(s.entries, s.tab)),
                                                   std::to_string(s.rowEntry.size())});
    const int share = party && inParty ? partywin::expShare() : -1;
    const Rml::String hint =
        !padNow ? say(Text::SocialMouseHint)
                : settings::fmt(say(Text::SocialPadHint), {uapad::buttonLabel(0), uapad::buttonLabel(4),
                                                           uapad::buttonLabel(5), uapad::buttonLabel(1)});
    uikit::Values(s.live.doc)(v.tabs, std::vector<Rml::String>{say(Text::SocialFriends), say(Text::SocialParty)})(
        v.tab, int(s.tab))(v.header, !party    ? say(Text::SocialFriends)
                                     : inParty ? s.partyName
                                               : say(Text::SocialNoParty))(v.count, count)(
        v.exp, share < 0 ? "" : say(share ? Text::SocialExpEven : Text::SocialExpEach))(
        v.settings, sc::settingsHere(s.tab, inParty) ? say(Text::SocialSettings) : "")(
        v.empty, say(party ? Text::SocialNoPartyHint : Text::SocialNoFriendsHint))(v.hint, hint)(
        v.padRow, padNow ? s.padRow : -1)(v.nameHint, say(Text::SocialNameField))(v.add, say(Text::SocialAdd))(
        v.inviteOn, sc::nameInvite(s.tab, inParty))(v.invite, say(Text::SocialInviteButton))(  // 3.0.24-beta.32
        v.createOn, sc::nameCreate(s.tab, inParty))(v.create, say(Text::SocialCreateButton))(  // 3.0.24-beta.51
        v.partyHint, say(Text::SocialPartyNameField));
}

}  // namespace

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.codePage = codePage;
    s.turn(on, "social: [interface] social");
    s.make("social", ul::rml(), [&s](Rml::DataModelConstructor& m) {
        ul::bind(m, s.mv);
        uikit::on(m, "so_tab", [&s](int tab) { showTab(s, sc::Tab(std::clamp(tab, 0, 1))); });
        uikit::on(m, "so_choose", [&s](int row) {
            if (personAt(s, row)) choose(s, s.rowEntry[size_t(row)]);
            if (s.mv.menuRow != row) closeMenu(s);
        });
        uikit::on(m, "so_down", [&s](Rml::Event& e, int row) {
            if (e.GetParameter<int>("button", 0) == 1) openMenu(s, row);
        });
        uikit::on(m, "so_whisper", [&s](int row) {
            const sc::Entry* const e = personAt(s, row);
            if (!e || e->self || !e->online) return;
            choose(s, s.rowEntry[size_t(row)]);
            send(s, sc::Action::Whisper, "whisper (twice on a person)");
        });
        uikit::on(m, "so_quick", [&s](int row, int which) {
            const sc::Entry* const e = personAt(s, row);
            if (!e || which < 0 || which > 1) return;
            if (const sc::Item q = quickOf(s, *e)[size_t(which)]; q != kNone) doItem(s, row, q);
        });
        uikit::on(m, "so_item", [&s](int item) {
            if (item >= 0 && item < int(s.menuItems.size())) doItem(s, s.mv.menuRow, s.menuItems[size_t(item)]);
        });
        uikit::on(m, "so_settings", [&s] { send(s, sc::Action::Settings, "settings (the header)"); });
        uikit::on(m, "so_add", [&s] {
            if (askFriend(s, s.mv.addName)) uikit::put(s.live.doc, "add_name", s.mv.addName, "");
        });
        uikit::on(m, "so_invite", [&s] {  // 3.0.24-beta.32: «Група»'s invite by name
            if (inviteByName(s, s.mv.inviteName)) uikit::put(s.live.doc, "invite_name", s.mv.inviteName, "");
        });
        // 3.0.24-beta.51 (the audit 28.11, C6): «Створити групу» - the game's own /organize with the field's name
        uikit::on(m, "so_create", [&s] {
            const std::string line = sc::organizeLine(narrowed(widened(s.mv.partyName, CP_UTF8), s.codePage));
            // 3.0.29-beta.60: a name that did not go stays in the field (the field takes 23 letters, as the server)
            if (line.empty() || !chatwheelwin::sendCommand(line)) return;
            LOG_INFO("social: «Створити групу» - the game's /organize sent (a name of %zu bytes)",
                     line.size() - std::strlen("/organize \"\""));
            uikit::put(s.live.doc, "party_name", s.mv.partyName, "");
        });
        uikit::on(m, "so_close", [&s] { send(s, sc::Action::Close, "close"); });
    });
    const bool world = inGameWorld();
    const uint32_t window = world ? kSocial.now() : 0;
    const bool again = world && hold(s, window, on);
    if (again) {  // 3.0.24-beta.55: its key again - closed as the game's own window would be
        send(s, sc::Action::Close, "its key again (Alt+H) - closed");
        s.held = 0;
    }
    if (!s.open(on && window && !again, game, k, targetWidth, targetHeight)) return;
    if (s.fresh) {
        s.padRow = -1;
        closeMenu(s);
        LOG_INFO("social: the game's friends and party window - the new card shows it");
    }
    s.tab = read32(window + kTab) ? sc::Tab::Party : sc::Tab::Friends;
    s.entries = readList(s, window);
    const uint32_t partyName = read32(kPartyName);
    char name[25] = {};
    s.partyName = partyName && readGame(partyName, name, 24) ? utf8Of(widened(name, s.codePage)) : "";
    fill(s, window);
    s.put([&s](int w, int h) {
        return cardplace::inside(int(s.targetW * 0.66f), int(s.targetH * 0.20f), w, h, s.targetW, s.targetH);
    });
    // 3.0.27-beta.86 (F209): the pad's person in the list's sight, and a person's menu opened under the last one seen
    s.live.follow(".row", s.mv.padRow, std::to_string(int(s.tab)));
    if (s.live.shown) s.menuOpened.frame(*s.live.doc.doc(), ".pmenu", s.mv.menuRow);
}

void rawPacket(uint16_t id, const uint8_t* p) {  // 3.0.24-beta.27: the friends' accounts (core/friend_ids)
    if (!p || (id != 0x0201 && id != 0x020a)) return;
    const size_t size = id == 0x0201 ? (size_t(p[2]) | size_t(p[3]) << 8) : 10;
    g_friends.feed(id, p, size);
}

bool close() {
    State& s = state();
    if (!s.shown) return false;
    send(s, sc::Action::Close, "Esc - close");
    return true;
}

void beforeGameDraw() {
    State& s = state();
    if (s.on && inGameWorld()) hold(s, kSocial.now(), true);
}

// 3.0.18-beta.141: the controller walks the people (up / down), A opens one's menu - left / right its items, A
// does one, B shuts it (B again closes the card); LB / RB the tabs
void padCommand(PadCommand c) {
    State& s = state();
    if (!s.shown) return;
    const int rows = int(s.rowEntry.size()), items = int(s.menuItems.size());
    int& r = s.padRow;
    if (r >= rows) r = rows - 1;
    const int item = s.mv.menuFocus;
    const bool menu = s.mv.menuRow >= 0 && s.mv.menuRow == r;
    switch (c) {
        case PadCommand::Up:
        case PadCommand::Down:
            if (rows == 0) break;
            r = std::clamp(r < 0 ? 0 : r + (c == PadCommand::Up ? -1 : 1), 0, rows - 1);
            choose(s, s.rowEntry[size_t(r)]);
            closeMenu(s);
            break;
        case PadCommand::Left:
            if (menu) setMenu(s, r, std::max(0, item - 1));
            break;
        case PadCommand::Right:
            if (menu) setMenu(s, r, std::min(items - 1, item + 1));
            break;
        case PadCommand::Press:
            if (!menu) openMenu(s, r);
            else if (item >= 0 && item < items) doItem(s, r, s.menuItems[size_t(item)]);
            break;
        case PadCommand::TabBack:
        case PadCommand::TabOn:
            showTab(s, s.tab == sc::Tab::Party ? sc::Tab::Friends : sc::Tab::Party);
            r = -1;
            break;
        case PadCommand::Close:
            if (s.mv.menuRow >= 0) closeMenu(s);
            else send(s, sc::Action::Close, "the controller's close");
            break;
    }
}

void inviteToParty(const std::string& utf8Name) { inviteByName(state(), utf8Name); }  // 3.0.26-beta.7
void askToBeFriends(const std::string& utf8Name) { askFriend(state(), utf8Name); }

LiveCard& card() { return state(); }

}  // namespace uagfx::win::socialcardwin
