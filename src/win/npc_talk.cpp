#include "win/npc_talk.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "core/layout.hpp"
#include "core/npc_menu.hpp"
#include "core/npc_talk.hpp"
#include "core/settings/strings.hpp"
#include "core/window_panel.hpp"
#include "core/world_windows.hpp"
#include "pad/win/client_npc.hpp"
#include "win/chat_window.hpp"
#include "win/code_page.hpp"
#include "win/frame_recent.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/game_mode.hpp"
#include "win/game_wnd.hpp"
#include "win/live_card.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/window_stack.hpp"
#include "win/words.hpp"

namespace uagfx::win::npcwin {
namespace {

namespace nt = uagfx::npctalk;
using settings::Text;

// uaRO.exe's NPC windows (the pad's client_npc has their buttons): the text window (0x10) - the button Enter presses
// +0x58 (0x98 Next, 0x87 Close, 0x75 none), +0x88 set when a Next was pressed (the next words begin a new page, its
// SendMsg 0x1A); the menu (0x11) - its rows' option numbers (an int vector +0x68 .. +0x6C), its list (+0x74) and the
// list's chosen row (+0x64); the number field (0x38)
constexpr gamewnd::Known kSay{0x727F7C, 0x698CF0}, kMenu{0x727F80, 0x699080}, kNumber{0x728038, 0x6989F8};
constexpr uint32_t kDefaultButton = 0x58, kNewPage = 0x88;
constexpr uint32_t kRowsBegin = 0x68, kRowsEnd = 0x6C, kList = 0x74, kListChosen = 0x64;
constexpr int kBtnNext = 0x98, kBtnClose = 0x87;

// 3.0.18-beta.88 (live windows, group 3): the NPC's talk a live window - its lines' colour runs, its options in two
// columns by flexbox, its button; RmlUi's clicks, the drag by its ground kept
const char* kLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw npw" data-style-background-color="ground">
<div class="head"><span class="title">{{name}}</span><span class="count">{{place}}</span></div>
<span class="x ctl" data-event-click="np_close()"><span class="cxa"></span><span class="cxb"></span></span>
<div id="talk" class="talk" data-style-max-height="talk_most"><div class="tline" data-for="l : lines"><span
  data-for="r : l.runs" data-style-color="r.colour">{{r.text}}</span></div></div>
<div class="btns" data-if="button != ''"><div class="btn main ctl" data-event-click="np_button()">{{button}}</div></div>
<div class="foot"><span class="hint">{{keys}}</span></div>
<div id="ring" class="ring"></div>
</body></rml>)RML";

// 3.0.24-beta.27 (docs/superpowers/specs/2026-11-27-item-windows-redesign-design.md, «Разговор с NPC»: «выбор —
// отдельный список, который ведут мышь (наведение, колесо, клик), клавиатура (↑ ↓, 1–5, Enter, Esc) и геймпад»; the
// old game's menu window beside its talk): the choice's own live window - a row an option (its number, its words,
// «last time»), placed by core/npc_menu right of the talk (else left, else under it); its keys and the pad's as the
// talk's (key, padCommand)
const char* kMenuLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw npm" data-style-background-color="ground">
<div class="opts"><div class="opt ctl" data-for="o, i : options" data-class-on="i == selected"
  data-event-click="np_choose(i)"><span
  class="num">{{i + 1}}</span><span class="otext"><span data-for="r : o.runs"
  data-style-color="r.colour">{{r.text}}</span></span><span class="last"
  data-if="o.last">{{last_time}}</span></div></div>
<div id="ring" class="ring"></div>
</body></rml>)RML";

struct RunView {
    Rml::String text, colour;
    bool operator==(const RunView& o) const { return text == o.text && colour == o.colour; }
};
struct LineView {
    std::vector<RunView> runs;
    bool operator==(const LineView& o) const { return runs == o.runs; }
};
struct AnswerView {
    std::vector<RunView> runs;  // 3.0.18-beta.179 (R-P7RFV2): its colours as the game's list draws them
    bool last = false;
    bool operator==(const AnswerView& o) const { return runs == o.runs && last == o.last; }
};

struct State : LiveCard {
    State() : LiveCard(winstack::Win::Npc) { beside = &menu; }
    uilive::Window menu;  // 3.0.24-beta.27: the choice's own list
    // 3.0.18-beta.238 (the tester: «пробивається старе біле окошко, бо дальше змінюється на нове»): the game's text and
    // menu windows held from their first draw while ours can show - on, a game window, its scale and size known
    gamewnd::Hidden sayHeld, menuHeld;
    bool canShow = false;
    std::vector<LineView> lineViews;
    std::vector<AnswerView> answers;
    // 3.0.24-beta.51 (the audit 28.11, N5): «Текст — як у сервера» no longer shown - a note for the makers
    Rml::String name, place, buttonWord, keys, lastTime;
    // 3.0.27-beta.86 (F209): the page's words scroll past the room over the hotbar; a new page from its top
    Rml::String talkMost = "9999dp";
    int selected = -1;
    int pageNo = 0;
    nt::Steady steady;       // 3.0.24-beta.51 (N3): the talk's top kept between its steps
    int cutin = 255;         // 3.0.24-beta.51 (N4): the NPC's picture's type (255 none)
    ULONGLONG openedAt = 0;  // 3.0.22-beta.2: the talk's opening - its frames told 1.5 s later
    ULONGLONG talkAt = 0;    // 3.0.26-beta.7: the talk last seen open (talkSeenAt)
    int openTold = 0;
    unsigned codePage = 0;
    uint32_t npc = 0;
    std::vector<std::string> lines, options;  // as the server sent them (the game's code page)
    nt::Talk talk;
    int told = 0;
    // 3.0.11-beta.255 (the concept «Разговор с NPC с геймпада», stage 1): the option chosen last time, A's wait
    bool remember = true;
    int remembered = -1;                 // the one chosen last time at this menu
    std::string menuShown;               // the menu's key whose remembered option was put (once a menu)
    std::map<std::string, int> choices;  // the character's
    std::string choicesOf;               // whose they are (its name)
    std::string content;                 // the page's words, options and button: a change starts A's wait
    uint64_t changedAt = 0;
    int heldTold = 0;
};

State& state() {
    static State s;
    return s;
}

std::vector<std::string> tokens(const std::string& text) {  // as the game's strtok splits the menu: no empty ones
    std::vector<std::string> out;
    size_t from = 0;
    while (from <= text.size()) {
        size_t end = text.find(':', from);
        if (end == std::string::npos) end = text.size();
        if (end > from) out.push_back(text.substr(from, end - from));
        from = end + 1;
    }
    return out;
}

// The talk's lower edge: 200 dp over the screen's
int footOf(const State& s) { return s.targetH - int(std::lround(200 * s.scale)); }

// 3.0.11-beta.255: uaro-graphics\npc-choices-<the name's bytes in hex>.txt
std::string choicesPath(const std::string& name) {
    std::string hex;
    char b[3];
    for (unsigned char c : name) {
        std::snprintf(b, sizeof b, "%02x", c);
        hex += b;
    }
    return layout::join(gameDir(), "uaro-graphics\\npc-choices-" + hex + ".txt");
}

void loadChoices(State& s) {
    const std::string name = readOwnName();
    if (name == s.choicesOf) return;
    s.choicesOf = name;
    s.choices.clear();
    std::string text;
    if (!name.empty() && readTextFile(choicesPath(name), text)) s.choices = nt::readChoices(text);
}

void remember(State& s, int row) {
    if (!s.remember || row < 0 || s.talk.options.empty()) return;
    loadChoices(s);
    if (s.choicesOf.empty()) return;
    const std::string key = nt::menuKey(s.talk);
    if (const auto at = s.choices.find(key); at != s.choices.end() && at->second == row) return;
    if (s.choices.size() >= nt::kChoicesMost) s.choices.erase(s.choices.begin());
    s.choices[key] = row;
    const std::string path = choicesPath(s.choicesOf);
    if (!writeFileAtomic(path, nt::writeChoices(s.choices))) LOG_INFO("npc: %s cannot be written", path.c_str());
}

// The list of the game's menu that is open, 0 none; its chosen row
uint32_t menuList() {
    const uint32_t menu = kMenu.now();
    return menu ? read32(menu + kList) : 0;
}
int chosenRow() {
    const uint32_t list = menuList();
    return list ? int(read32(list + kListChosen)) : -1;
}

bool choose(State& s, int row, const char* by) {
    const uint32_t list = menuList();
    if (!list || row < 0 || row >= int(s.talk.options.size())) return false;
    write32(list + kListChosen, uint32_t(row));
    remember(s, row);  // 3.0.11-beta.255
    const bool done = uapad::clientnpc::answer(uapad::DialogCommand::MenuOk);
    if (s.told++ < 20) LOG_INFO("npc: %s chose the option %d %s", by, row + 1, done ? "(the menu's own OK)" : "- not");
    return done;
}

bool press(State& s, uapad::DialogCommand c, const char* by) {
    if (c == uapad::DialogCommand::MenuOk) remember(s, chosenRow());  // 3.0.11-beta.255
    const bool done = uapad::clientnpc::answer(c);
    if (s.told++ < 20)
        LOG_INFO("npc: %s - %s %s", by,
                 c == uapad::DialogCommand::Next        ? "next"
                 : c == uapad::DialogCommand::Close     ? "close"
                 : c == uapad::DialogCommand::MenuOk    ? "the menu's OK"
                 : c == uapad::DialogCommand::MenuCancel ? "the menu's cancel"
                                                         : "up or down",
                 done ? "(the game's own button)" : "- not done");
    return done;
}

// The menu's choice moved by the pad's buttons or PgUp / PgDn; false: no menu
bool walkAnswers(State& s, nt::Move m) {
    const uint32_t list = menuList();
    const int to = nt::moved(chosenRow(), int(s.talk.options.size()), m);
    if (!list || to < 0) return false;
    write32(list + kListChosen, uint32_t(to));
    return true;
}

// The page's words by `rows` of theirs (0: by what the window shows, `on` or back); false: all of them are in sight
bool walkPage(State& s, int rows, bool on) {
    Rml::Element* talk = s.live.shown ? s.live.doc.byId("talk") : nullptr;
    if (!talk) return false;
    const float row = 20 * uaui::dp() * s.live.doc.zoomed();  // .npw .tline
    const float by = rows ? float(rows) * row : std::max(row, talk->GetClientHeight() - row);
    return uikit::scrollBy(*talk, on ? by : -by);
}

void closeOrCancel(State& s, const char* by) {
    press(s, kMenu.now() ? uapad::DialogCommand::MenuCancel : uapad::DialogCommand::Close, by);
}

// What the game's windows have now: the server's words, the menu's options or the button waited for
nt::Talk readTalk(const State& s, uint32_t sayWin, uint32_t menuWin) {
    const auto utf8 = [&s](const std::string& words) { return utf8Of(widened(words, s.codePage)); };
    nt::Talk t;
    for (const std::string& line : s.lines) t.lines.push_back(utf8(line));
    if (menuWin) {
        const uint32_t begin = read32(menuWin + kRowsBegin), end = read32(menuWin + kRowsEnd);
        for (uint32_t at = begin; begin && at < end && at < begin + 4 * 255; at += 4) {
            const int i = int(read32(at));
            t.options.push_back(i >= 0 && i < int(s.options.size()) ? utf8(s.options[size_t(i)])
                                                                    : "#" + std::to_string(i + 1));
        }
        t.selected = chosenRow();
    } else {
        const int def = int(read32(sayWin + kDefaultButton));
        t.button = def == kBtnNext ? nt::Button::Next : def == kBtnClose ? nt::Button::Close : nt::Button::None;
    }
    t.place = readGameMap();
    return nt::named(t);
}

// 3.0.11-beta.255: the option chosen last time at this menu; as the menu opens, it is put as the chosen one
void putRemembered(State& s) {
    s.remembered = -1;
    if (s.talk.options.empty()) return;
    const std::string menu = nt::menuKey(s.talk);
    loadChoices(s);
    const auto at = s.choices.find(menu);
    if (s.remember && at != s.choices.end() && at->second < int(s.talk.options.size())) s.remembered = at->second;
    if (menu == s.menuShown) return;
    s.menuShown = menu;
    const uint32_t list = menuList();
    if (s.remembered < 0 || !list) return;
    write32(list + kListChosen, uint32_t(s.remembered));
    s.talk.selected = s.remembered;
    if (s.told++ < 20) LOG_INFO("npc: the option %d chosen last time put first at this menu", s.remembered + 1);
}

// 3.0.11-beta.255: a new page, menu or button - A taken after kGuardMs
void watchContent(State& s) {
    std::string content = std::to_string(int(s.talk.button)) + '|';
    for (const std::string& l : s.talk.lines) content += l + '\n';
    for (const std::string& o : s.talk.options) content += o + '|';
    if (content == s.content) return;
    s.content = std::move(content);
    s.changedAt = GetTickCount64();
}

std::vector<RunView> runViews(const std::vector<nt::Run>& runs) {
    std::vector<RunView> out;
    for (const nt::Run& r : runs) {
        char colour[16];
        std::snprintf(colour, sizeof colour, "#%06x",
                      unsigned(uaui::themed(r.rgb, uitheme::Group::Windows) & 0xFFFFFF));
        out.push_back(RunView{r.text, colour});
    }
    return out;
}

void fill(State& s) {
    const nt::Talk& t = s.talk;
    std::vector<LineView> lines;
    for (const std::string& l : t.lines) lines.push_back(LineView{runViews(nt::colours(l, 0xEEF2F8))});
    uikit::put(s.live.doc, "lines", s.lineViews, std::move(lines));
    const float dp = uaui::dp() * windowstack::sizeOf(winstack::Win::Npc);
    uikit::put(s.live.doc, "talk_most", s.talkMost, std::to_string(nt::mostTalk(footOf(s), dp)) + "dp");
    uikit::Values(s.live.doc)(s.name, t.name)(s.place, t.place)(s.keys, say(Text::NpcKeys))(
        s.buttonWord, t.button == nt::Button::Next    ? say(Text::NpcNext)
                      : t.button == nt::Button::Close ? say(Text::SkillsPadClose)
                                                      : "");
    std::vector<AnswerView> answers;
    for (const std::vector<nt::Run>& runs : nt::optionRuns(t.options, 0xEEF2F8))
        answers.push_back(AnswerView{runViews(runs), int(answers.size()) == s.remembered});
    uikit::put(s.menu.doc, "options", s.answers, std::move(answers));
    uikit::put(s.menu.doc, "last_time", s.lastTime, say(Text::NpcLastTime));  // 3.0.11-beta.255
    uikit::put(s.menu.doc, "selected", s.selected, t.selected);
}

// The two documents, made once
void makeBoth(State& s) {
    s.make("npc", kLive, [&s](Rml::DataModelConstructor& m) {
        uikit::rows<RunView>(m, "text", &RunView::text, "colour", &RunView::colour);
        uikit::rows<LineView>(m, "runs", &LineView::runs);
        m.Bind("lines", &s.lineViews);
        m.Bind("name", &s.name);
        m.Bind("place", &s.place);
        m.Bind("button", &s.buttonWord);
        m.Bind("keys", &s.keys);
        m.Bind("talk_most", &s.talkMost);
        uikit::on(m, "np_button", [&s] {
            press(s, s.talk.button == nt::Button::Next ? uapad::DialogCommand::Next : uapad::DialogCommand::Close,
                  "its button");
        });
        uikit::on(m, "np_close", [&s] { closeOrCancel(s, "its close"); });
    });
    s.menu.make("npc menu", kMenuLive, [&s](Rml::DataModelConstructor& m) {
        uikit::rows<RunView>(m, "text", &RunView::text, "colour", &RunView::colour);
        uikit::rows<AnswerView>(m, "runs", &AnswerView::runs, "last", &AnswerView::last);
        m.Bind("options", &s.answers);
        m.Bind("last_time", &s.lastTime);
        m.Bind("selected", &s.selected);
        m.Bind("ground", &s.ground);
        uikit::on(m, "np_choose", [&s](int i) { choose(s, i, "a click"); });
    });
}

}  // namespace

void packet(const packets::Event& e) {
    State& s = state();
    if (const auto* m = std::get_if<packets::NpcSay>(&e)) {
        const uint32_t sayWin = kSay.now();
        if (!sayWin || m->npc != s.npc || read32(sayWin + kNewPage)) s.lines.clear(), ++s.pageNo;  // a new talk or page
        s.npc = m->npc;
        s.lines.push_back(m->text);
        if (s.lines.size() > 200) s.lines.erase(s.lines.begin());  // 3.0.27-beta.86: 40 before - three pages have more
    } else if (const auto* m = std::get_if<packets::NpcMenu>(&e)) {
        s.npc = m->npc;
        s.options = tokens(m->text);
    } else if (const auto* c = std::get_if<packets::Cutin>(&e)) {  // 3.0.24-beta.51 (N4): the NPC's picture's side
        s.cutin = c->image.empty() ? 255 : int(c->type);
    }
}

void frame(HWND game, bool on, bool remember, unsigned codePage, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.codePage = codePage;
    if (remember != s.remember) {  // 3.0.11-beta.255
        s.remember = remember;
        LOG_INFO("npc: [interface] npc_remember = %d", remember ? 1 : 0);
    }
    s.turn(on, "npc: [interface] npc_talk");
    makeBoth(s);
    // 3.0.22-beta.2 (the owner: «когда нажимаю на нпс, оно какбуто подлагивает»): the frames round the talk's opening
    if (s.openedAt && GetTickCount64() >= s.openedAt + 1500) {
        if (const std::string w = framerecent::around(s.openedAt, 1500); !w.empty())
            LOG_INFO("npc: the talk's opening - %s", w.c_str());
        s.openedAt = 0;
        ++s.openTold;
    }
    talkSeenAt();  // 3.0.26-beta.7: kept each frame (the talk's end known after it)
    // 3.0.11-beta.195 (the tester: the Kafras' menus «у старому стилі»): a script's menu with no words before it is
    // the game's menu window alone - the talk shows it too, its options alone
    const bool world = inGameWorld();
    const uint32_t sayWin = world ? kSay.now() : 0, menuWin = world ? kMenu.now() : 0;
    s.canShow = on && game && k > 0 && targetWidth > 0 && targetHeight > 0;
    s.sayHeld.hold(sayWin, s.canShow, nullptr);
    s.menuHeld.hold(menuWin, s.canShow, nullptr);
    if (!sayWin) s.lines.clear();
    if (!menuWin) s.menuShown.clear();
    if (!sayWin && !menuWin) s.options.clear();
    if (!s.open(on && (sayWin || menuWin), game, k, targetWidth, targetHeight)) {
        s.steady = {};  // 3.0.24-beta.51: a new talk's top anew
        s.content.clear();
        return;
    }
    s.talk = readTalk(s, sayWin, menuWin);
    putRemembered(s);
    watchContent(s);
    if (s.fresh) {
        if (s.told++ < 20)
            LOG_INFO("npc: the talk in the interface's window - %zu line(s), %zu option(s), the NPC %u",
                     s.talk.lines.size(), s.talk.options.size(), s.npc);
        if (s.openTold < 20) s.openedAt = GetTickCount64();
    }
    fill(s);
    s.put([&s](int w, int h) {
        return cardplace::At{(s.targetW - w) / 2, nt::topOf(s.steady, footOf(s), h)};
    }, ".btn, .x");
    s.live.follow(".tline", -1, std::to_string(s.pageNo));
    // 3.0.24-beta.27: the choice's own list beside the talk; .51 (N4): off the NPC's picture's side
    int x = 0, y = 0, w = 0, h = 0;
    s.box(x, y, w, h);
    const panel::Box talk{float(x), float(y), float(w), float(h)};
    s.putBeside(!s.answers.empty(), [&](int listW, int listH) {
        const panel::Box at =
            npcmenu::place(talk, float(listW), float(listH), s.targetW, s.targetH, npcmenu::sideOf(s.cutin));
        return cardplace::At{int(at.x), int(at.y)};
    });
    s.menu.follow(".opt", s.selected, s.menuShown);
}

bool shown() { return state().shown; }

bool on() { return state().on; }

bool numberOpen() { return inGameWorld() && kNumber.now(); }

bool padCommand(uapad::DialogCommand c) {
    using uapad::DialogCommand;
    State& s = state();
    if (!s.shown) return false;
    const uint64_t now = GetTickCount64();
    switch (c) {
        case DialogCommand::Next:
        case DialogCommand::MenuOk:
            if (nt::waiting(s.changedAt, now) > 0) {  // a new page or menu: A not taken yet
                if (s.heldTold++ < 10) LOG_INFO("npc: the controller's A held - the page or menu is new");
                return true;
            }
            if (c == DialogCommand::MenuOk) remember(s, chosenRow());
            return false;
        case DialogCommand::MenuUp: return walkAnswers(s, nt::Move::Up);
        case DialogCommand::MenuDown: return walkAnswers(s, nt::Move::Down);
        case DialogCommand::MenuPageUp: return walkAnswers(s, nt::Move::PageUp);
        case DialogCommand::MenuPageDown: return walkAnswers(s, nt::Move::PageDown);
        case DialogCommand::TextUp:
        case DialogCommand::TextDown: walkPage(s, 3, c == DialogCommand::TextDown); return true;
        default: return false;
    }
}

namespace {
// 3.0.13-beta.10: the NPC's picture - the windows' manager's +0x198 (made by FUN_004ab7e0, its class 0x69B048); the
// game mode's messages (vtable + 0x14, FUN_005707d0 in this build): 0x71 shows a picture, an empty one with type -1
// closes it (the packet 0x01B3 with 255, uaRO.exe 0x57B657)
constexpr gamewnd::Known kCutin{gamewnd::kManager + worldwindows::kNpcPictureAt, worldwindows::kNpcPicture};
constexpr uint32_t kCutinMsg = 0x71;
bool g_cutinEsc = true;
int g_cutinTold = 0;
}  // namespace

void setCutinEsc(bool on) { g_cutinEsc = on; }

void cutinEsc(UINT m, WPARAM wp) {
    if (!g_cutinEsc || m != WM_KEYDOWN || wp != VK_ESCAPE) return;
    if (chatwin::escForLine()) return;  // 3.0.26-beta.34: this Esc lets the chat's line go - the picture with the next
    const uint32_t w = kCutin.now();
    if (!w || !read32(w + gamewnd::kShown)) return;
    const uint32_t mode = gamemode::standing();
    if (!mode) return;
    static const char none[1] = {0};
    gamemode::send(mode, int(kCutinMsg), int(reinterpret_cast<uintptr_t>(none)), -1);
    if (g_cutinTold++ < 5) LOG_INFO("npc: Esc - the NPC's picture closed as the server closes it");
}

bool key(UINT m, WPARAM wp, LPARAM) {
    State& s = state();
    if (m != WM_KEYDOWN || !s.shown || kNumber.now() || !chatwin::inputEmpty()) return false;
    const bool menu = kMenu.now() != 0;
    const int digit = npcmenu::byKey(unsigned(wp), int(s.talk.options.size()));  // 3.0.24-beta.27
    if (digit >= 0) {
        if (!menu) return false;
        choose(s, digit, "a key");
        return true;
    }
    switch (wp) {
        case VK_RETURN:
            if (menu)
                press(s, uapad::DialogCommand::MenuOk, "Enter");
            else if (s.talk.button != nt::Button::None)
                press(s, s.talk.button == nt::Button::Next ? uapad::DialogCommand::Next : uapad::DialogCommand::Close,
                      "Enter");
            else
                return false;
            return true;
        case VK_ESCAPE: closeOrCancel(s, "Esc"); return true;
        case VK_UP:
        case VK_DOWN:
            if (!menu) return walkPage(s, 3, wp == VK_DOWN);
            press(s, wp == VK_UP ? uapad::DialogCommand::MenuUp : uapad::DialogCommand::MenuDown, "an arrow");
            return true;
        case VK_PRIOR:
        case VK_NEXT:  // 3.0.27-beta.86: a long page's, a long menu's - else the chat's own scroll
            if (!menu) return walkPage(s, 0, wp == VK_NEXT);
            return int(s.talk.options.size()) > nt::kPage &&
                   walkAnswers(s, wp == VK_NEXT ? nt::Move::PageDown : nt::Move::PageUp);
        default: return false;
    }
}

void beforeGameDraw() {
    State& s = state();
    // 3.0.18-beta.238: not only once ours is shown - the window the game made this frame (a Kafra's first words) was
    // drawn by it once before ours took its place at the present
    if (!s.on || !s.canShow || !inGameWorld()) return;
    s.sayHeld.hold(kSay.now(), true, nullptr);
    s.menuHeld.hold(kMenu.now(), true, nullptr);
}

unsigned long long talkSeenAt() {  // 3.0.26-beta.7
    State& s = state();
    if (s.shown || (inGameWorld() && (kSay.now() || kMenu.now()))) s.talkAt = GetTickCount64();
    return s.talkAt;
}

LiveCard& card() { return state(); }

}  // namespace uagfx::win::npcwin
