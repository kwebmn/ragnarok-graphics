#include "win/command_window.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/command_card.hpp"
#include "core/settings/strings.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/game_mode.hpp"
#include "win/game_wnd.hpp"
#include "win/live_card.hpp"
#include "win/log.hpp"
#include "win/words.hpp"

namespace uagfx::win::commandwin {
namespace {

namespace cc = uagfx::commandcard;
using settings::Text;

// uaRO.exe's: the command window (its tabs' control and that one's chosen tab); the session's lists (the first, past
// the last; 8 bytes each); the game mode's message of a command by its code and the windows' manager's keys (thiscall:
// the key, 10000 as with Alt)
constexpr gamewnd::Known kList{gamewnd::kManager + 0x1E0, 0x69A2F0, 0x48EEE0};
constexpr const char* kListWindow = "commands: the game's command list";
constexpr uint32_t kTabsAt = 0x60, kTabChosen = 0x30;
constexpr uint32_t kSession = 0x771148, kSwitches = kSession + 0x1914, kCommands = kSession + 0x1924;
constexpr uint32_t kStates = kSession + 0x1934, kKeys = kSession + 0x1944;
constexpr uint32_t kKeyHandler = 0x4D96E0;
constexpr int kCloseButton = 0x87, kCommandMsg = 0x2F, kHi = 0x96, kAsAlt = 10000, kMost = 64;
constexpr int kWindows = 2;  // the tab of the windows' keys, after the switches' and the commands'
using KeyFn = int(__attribute__((thiscall)) *)(uint32_t manager, int key, int how);

// 3.0.18-beta.73 (the big six, F): the window a live document - tabs and rows by flexbox, RmlUi's clicks
const char* kLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw cw" data-style-background-color="ground">
<div class="head"><span class="title">{{title}}</span></div>
<span class="x ctl" data-event-click="shut()"><span class="cxa"></span><span class="cxb"></span></span>
<div class="tabs"><span class="tab ctl" data-for="t, i : tabs" data-class-on="i == tab"
  data-event-click="tab_pick(i)">{{t}}</span></div>
<div class="grid"><div class="row ctl" data-for="e, i : rows" data-event-click="use_row(i)"><span class="key"
  data-if="e.key != ''">{{e.key}}</span><span class="name">{{e.text}}</span><span class="state" data-if="e.state >= 0"
  data-class-on="e.state > 0">{{e.state > 0 ? on : off}}</span></div></div>
<div id="ring" class="ring"></div>
</body></rml>)RML";

struct RowView {
    Rml::String key, text;
    int state = -1;
    bool operator==(const RowView& o) const { return key == o.key && text == o.text && state == o.state; }
};

struct State : LiveCard {
    State() : LiveCard(winstack::Win::Commands) {}
    gamewnd::Hidden game;
    std::vector<RowView> rows;
    std::vector<Rml::String> tabs;
    int tab = 0;
    Rml::String title, onWord, offWord;
    std::vector<cc::Entry> lists[3];
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

// The session's list at `first` (its past-the-last next): pairs of a word's address and a code
std::vector<std::pair<uint32_t, int>> pairs(uint32_t first) {
    std::vector<std::pair<uint32_t, int>> out;
    const uint32_t from = read32(first), past = read32(first + 4);
    if (!from || past <= from || (past - from) / 8 > uint32_t(kMost)) return out;
    for (uint32_t at = from; at < past; at += 8) out.emplace_back(read32(at), int(read32(at + 4)));
    return out;
}

std::string words(uint32_t at, unsigned codePage) {
    char buf[64] = {};
    if (!at || !readGame(at, buf, sizeof buf - 1)) return "";
    buf[sizeof buf - 1] = 0;
    return utf8Of(widened(buf, codePage));
}

// A window's name by its key - the driver's words; another key the game's own
std::string windowName(int vk, const std::string& game) {
    switch (vk) {
        case 'C': return say(Text::CmdWinChat);
        case 'A': return say(Text::CmdWinStatus);
        case 'D': return say(Text::CmdWinDetail);
        case 'O': return say(Text::CmdWinOptions);
        case 'E': return say(Text::CmdWinItems);
        case 'W': return say(Text::CmdWinCart);
        case 'S': return say(Text::CmdWinSkills);
        case 'Q': return say(Text::CmdWinEquip);
        case 'V': return say(Text::CmdWinBasic);
        case 'G': return say(Text::CmdWinGuild);
        case 'P': return say(Text::CmdWinParty);
        case 'I': return say(Text::CmdWinFriendSetup);
        case 'Z': return say(Text::CmdWinFriends);
        case 'H': return say(Text::CmdWinWhispers);
        case 'M': return say(Text::CmdWinMacros);
        case 'L': return say(Text::CmdWinEmotions);
        case 'J': return say(Text::CmdWinPet);
        default: return game;
    }
}

void readLists(State& s, unsigned codePage) {
    std::vector<std::pair<int, int>> states;
    for (const auto& [state, code] : pairs(kStates)) states.emplace_back(int(state), code);
    for (std::vector<cc::Entry>& list : s.lists) list.clear();
    for (int list = 0; list < kWindows; ++list) {
        for (const auto& [at, code] : pairs(list == 0 ? kSwitches : kCommands))
            s.lists[list].push_back(cc::Entry{words(at, codePage), code, -1});
        cc::markStates(s.lists[list], states);
    }
    for (const auto& [at, vk] : pairs(kKeys))
        s.lists[kWindows].push_back(cc::Entry{windowName(vk, words(at, codePage)), vk, -1});
}

// The entry `i` of the shown tab, as the game's click does it
void use(State& s, int i) {
    const std::vector<cc::Entry>& list = s.lists[s.tab];
    if (i < 0 || i >= int(list.size()) || !kList.now() || !inGameWorld()) return;
    const cc::Entry& e = list[size_t(i)];
    if (s.tab == kWindows) {
        if (s.told++ < 30) LOG_INFO("commands: %s - the window's key Alt+%c", e.text.c_str(), char(e.code));
        reinterpret_cast<KeyFn>(uintptr_t(kKeyHandler))(gamewnd::kManager, e.code, kAsAlt);
        return;
    }
    const uint32_t mode = gamemode::standing();
    if (!mode) return;
    if (s.told++ < 30) LOG_INFO("commands: %s - the game's command 0x%X", e.text.c_str(), unsigned(e.code));
    if (e.code == kHi) {  // /hi: three words after it (the greeting's), empty - as the game's click
        uint32_t none[12] = {};
        const int greeting = int(reinterpret_cast<uintptr_t>(none));
        gamemode::send(mode, kCommandMsg, e.code, greeting);
    } else {
        gamemode::send(mode, kCommandMsg, e.code);
    }
}

}  // namespace

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.turn(on, "commands: [interface] commands");
    s.make("commands", kLive, [&s](Rml::DataModelConstructor& m) {
        uikit::rows<RowView>(m, "key", &RowView::key, "text", &RowView::text, "state", &RowView::state);
        m.RegisterArray<std::vector<Rml::String>>();
        m.Bind("rows", &s.rows);
        m.Bind("tabs", &s.tabs);
        m.Bind("tab", &s.tab);
        m.Bind("title", &s.title);
        m.Bind("on", &s.onWord);
        m.Bind("off", &s.offWord);
        uikit::on(m, "tab_pick", [&s](int tab) {
            uikit::put(s.live.doc, "tab", s.tab, std::clamp(tab, 0, kWindows));
        });
        uikit::on(m, "use_row", [&s](int row) { use(s, row); });
        uikit::on(m, "shut", [] { close(); });
    });
    const uint32_t window = kList.now();
    s.game.hold(window, on, kListWindow);
    if (!s.open(on && window && inGameWorld(), game, k, targetWidth, targetHeight)) return;
    readLists(s, codePage);
    if (s.fresh) {  // its tab as the game's window has it
        const uint32_t tab = read32(read32(window + kTabsAt) + kTabChosen);
        uikit::put(s.live.doc, "tab", s.tab, tab <= uint32_t(kWindows) ? int(tab) : 0);
        LOG_INFO("commands: the game's command list (Alt+Y) - the new card shows it (%zu switches, %zu commands, %zu "
                 "windows)",
                 s.lists[0].size(), s.lists[1].size(), s.lists[kWindows].size());
    }
    std::vector<RowView> rows;
    for (const cc::Entry& e : s.lists[s.tab])
        rows.push_back(RowView{s.tab == kWindows ? cc::keyName(e.code) : "", e.text, e.state});
    uikit::put(s.live.doc, "rows", s.rows, std::move(rows));
    std::vector<Rml::String> tabs{say(Text::CmdTabSwitches), say(Text::CmdTabCommands), say(Text::CmdTabWindows)};
    uikit::put(s.live.doc, "tabs", s.tabs, std::move(tabs));
    uikit::Values(s.live.doc)(s.title, say(Text::CmdTitle))(s.onWord, say(Text::CmdOn))(s.offWord, say(Text::CmdOff));
    const size_t most = std::max({s.lists[0].size(), s.lists[1].size(), s.lists[kWindows].size()});
    s.put([&s, most](int w, int h) {  // its top by the longest of its lists: the same for each tab
        return cardplace::across(w, h, s.targetW, s.targetH, (s.targetH - cc::heightOf(most, s.scale)) / 3);
    }, ".row, .tab, .x");
}

bool close() {
    State& s = state();
    const uint32_t w = kList.now();
    if (!s.shown || !w) return false;
    if (s.told++ < 30) LOG_INFO("commands: closed (the window's 0x87)");
    gamewnd::press(w, kCloseButton);
    return true;
}

void beforeGameDraw() {
    State& s = state();
    if (s.on) s.game.hold(kList.now(), true, kListWindow);
}

LiveCard& card() { return state(); }

}  // namespace uagfx::win::commandwin
