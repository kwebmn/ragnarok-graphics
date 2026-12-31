#include "win/server_card.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/pick_card.hpp"
#include "core/settings/strings.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/game_wnd.hpp"
#include "win/live_card.hpp"
#include "win/log.hpp"
#include "win/words.hpp"

namespace uagfx::win::servercardwin {
namespace {

namespace pc = uagfx::pickcard;
using settings::Text;

// uaRO.exe's: the manager's windows' list (a node: next +0, the window +8), the server select's class and SendMsg,
// its list control and that control's items (16 bytes each: the words' pointer +4, their count +8), their end, the
// chosen one
constexpr uint32_t kList = gamewnd::kManager + 0x38, kServerClass = 0x6979D8, kServerSend = 0x4563C0;
constexpr uint32_t kControl = 0x60, kItems = 0x58, kItemsEnd = 0x5C, kChosen = 0x64, kSendMsgSlot = 0x94;
constexpr size_t kMostWindows = 128, kMostServers = 32;
constexpr const char* kServersWindow = "servers: the game's server select";

// 3.0.18-beta.106 (the owner: «делай 1-3», the login screens): the server select live - its rows clicked (a double
// click goes on), «Далі» and «Назад» RmlUi's; the game's list behind it as before
const char* kLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw pkw svw" data-style-background-color="ground">
<div class="head"><span class="title">{{title}}</span></div>
<div class="msg" data-if="message != ''">{{message}}</div>
<div class="list"><div class="row ctl" data-for="e, i : entries" data-class-on="i == selected"
  data-event-click="sv_choose(i)" data-event-dblclick="sv_ok()"><span class="name">{{e}}</span></div>
<div class="hint" data-if="entries.size == 0">{{empty}}</div></div>
<div class="btns"><div class="btn ctl" data-event-click="sv_cancel()">{{cancel}}</div>
<div class="btn main ctl" data-class-off="selected == -1" data-event-click="sv_ok()">{{ok}}</div></div>
<div id="ring" class="ring"></div>
</body></rml>)RML";

struct State : LiveCard {
    State() : LiveCard(winstack::Win::Servers) {}
    gamewnd::Away game;
    std::vector<Rml::String> entries;
    Rml::String title, message, ok, cancel, empty;
    int selected = -1;
    std::vector<packets::ServerList::Server> listed;  // 3.0.18-beta.153: the login server's list (its players)
    unsigned codePage = 0;
    uint32_t window = 0;
    bool pressed = false;  // 3.0.11-beta.171: the only server confirmed for this window
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

// The server select in the manager's list (kept nowhere else); none in the world
uint32_t gameServers() {
    if (inGameWorld()) return 0;
    const uint32_t head = read32(kList);
    if (!head) return 0;
    uint32_t node = read32(head);
    for (size_t n = 0; n < kMostWindows && node && node != head; ++n) {
        const uint32_t w = read32(node + 8);
        if (w && read32(w) == kServerClass && read32(read32(w) + kSendMsgSlot) == kServerSend) return w;
        node = read32(node);
    }
    return 0;
}

std::vector<std::string> readServers(const State& s, uint32_t control) {
    std::vector<std::string> out;
    const uint32_t base = read32(control + kItems), end = read32(control + kItemsEnd);
    if (!base || end < base) return out;
    const size_t count = std::min<size_t>((end - base) / 16, kMostServers);
    for (size_t i = 0; i < count; ++i) {
        const uint32_t ptr = read32(base + uint32_t(i) * 16 + 4), len = read32(base + uint32_t(i) * 16 + 8);
        char buf[129] = {};
        const bool named = ptr && len && len < sizeof buf && readGame(ptr, buf, len);
        out.push_back(named ? utf8Of(widened(buf, s.codePage)) : "");
        for (const auto& server : s.listed) {  // 3.0.18-beta.153: its players, as the login server told them
            const std::string name = utf8Of(widened(server.name, s.codePage));
            if (name.empty() || out.back().rfind(name, 0) != 0) continue;
            if (out.back().find(std::to_string(server.players)) == std::string::npos)
                out.back() += "  \xC2\xB7  " +
                              settings::fmt(say(Text::ServersPlayers), {std::to_string(server.players)});
            break;
        }
    }
    return out;
}

void choose(State& s, int row) {
    const uint32_t window = gameServers(), control = window ? read32(window + kControl) : 0;
    if (!control || row < 0 || row >= int(s.entries.size())) return;
    write32(control + kChosen, uint32_t(row));
    uikit::put(s.live.doc, "selected", s.selected, row);
}

void press(State& s, int id) {
    const uint32_t window = gameServers();
    if (!window || (id == pc::kOkButton && s.selected < 0)) return;
    if (s.told++ < 30)
        LOG_INFO("servers: %s - the game's 0x%X", id == pc::kOkButton ? "«Далі»" : "«Назад»", unsigned(id));
    gamewnd::press(window, id);
}

}  // namespace

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.codePage = codePage;
    s.turn(on, "servers: [interface] servers");
    s.live.anywhere = true;  // before the world
    s.make("server", kLive, [&s](Rml::DataModelConstructor& m) {
        m.RegisterArray<std::vector<Rml::String>>();
        m.Bind("entries", &s.entries);
        m.Bind("title", &s.title);
        m.Bind("message", &s.message);
        m.Bind("ok", &s.ok);
        m.Bind("cancel", &s.cancel);
        m.Bind("empty", &s.empty);
        m.Bind("selected", &s.selected);
        uikit::on(m, "sv_choose", [&s](int row) { choose(s, row); });
        uikit::on(m, "sv_ok", [&s] { press(s, pc::kOkButton); });
        uikit::on(m, "sv_cancel", [&s] { press(s, pc::kCancelButton); });
    });
    const uint32_t window = gameServers(), control = window ? read32(window + kControl) : 0;
    s.game.hold(window, on, kServersWindow);
    const uint32_t before = std::exchange(s.window, on && control ? window : 0);
    const bool another = s.window && s.window != before;
    if (another) s.pressed = false;
    std::vector<std::string> entries;
    if (s.window) {
        entries = readServers(s, control);
        const int chosen = int32_t(read32(control + kChosen));
        uikit::put(s.live.doc, "selected", s.selected, chosen < int(entries.size()) ? chosen : -1);
    }
    uikit::put(s.live.doc, "entries", s.entries, std::move(entries));
    const bool only = s.window && pc::autoChoice(s.entries.size(), s.selected) == 0;
    if (only && !std::exchange(s.pressed, true)) {  // 3.0.11-beta.171: the only one - on at once
        LOG_INFO("servers: the only server - chosen at once");
        choose(s, 0);
        press(s, pc::kOkButton);
    }
    if (!s.open(s.window && !only, game, k, targetWidth, targetHeight)) return;
    if (s.fresh || another) LOG_INFO("servers: the game's server select - the new card shows it");
    uikit::Values(s.live.doc)(s.title, say(Text::ServersTitle))(s.message, say(Text::ServersHint))(
        s.ok, say(Text::ServersNext))(s.cancel, say(Text::CharsBack))(s.empty, say(Text::ServersEmpty));
    s.put([&s](int w, int h) { return cardplace::box(w, h, s.targetW, s.targetH); });
    s.live.follow(".row", s.selected, "");
}

void beforeGameDraw() {
    State& s = state();
    if (s.on) s.game.hold(gameServers(), true, kServersWindow);
}

void padCommand(PadCommand c) {
    State& s = state();
    if (!s.shown) return;
    const int n = int(s.entries.size());
    switch (c) {
        case PadCommand::Up: choose(s, std::max(0, s.selected - 1)); break;
        case PadCommand::Down: choose(s, std::min(n - 1, s.selected + 1)); break;
        case PadCommand::Ok: press(s, pc::kOkButton); break;
        case PadCommand::Back: press(s, pc::kCancelButton); break;
    }
}

void packet(const packets::Event& e) {  // 3.0.18-beta.153
    if (const auto* l = std::get_if<packets::ServerList>(&e)) {
        state().listed = l->servers;
        LOG_INFO("servers: the login server's list - %zu server(s)", l->servers.size());
    }
}

LiveCard& card() { return state(); }

}  // namespace uagfx::win::servercardwin
