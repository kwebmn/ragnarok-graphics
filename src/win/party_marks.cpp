#include "win/party_marks.hpp"

#include <variant>

#include "core/reference_index.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/item_net.hpp"
#include "win/log.hpp"
#include "win/party_panel.hpp"
#include "win/pick_hook.hpp"
#include "win/real_ddraw.hpp"
#include "win/reference_load.hpp"
#include "win/uaui.hpp"
#include "win/world_mouse.hpp"
#include "pad/win/runtime.hpp"

namespace uagfx::win::partymarkswin {
namespace {

constexpr uint32_t kOwnAccount = 0x771F7C;

struct State {
    bool on = false;
    unsigned codePage = 1251;
    partymarks::Limiter limiter;
    partymarks::Board board;
    bool pressed = false;  // the middle button's press was ours: its let go too
    int sentTold = 0, heardTold = 0, refusedTold = 0;
};
State g;

std::string utf8(const std::string& game) { return utf8Of(widened(game, g.codePage)); }

// The monster's name for a target's line: the reference's, else its class
std::string mobName(int cls) {
    if (const std::shared_ptr<const refindex::Index> index = reference::index()) {
        const auto it = index->mobs.find(cls);
        if (it != index->mobs.end() && !it->second.name.empty()) return it->second.name;
    }
    return "#" + std::to_string(cls);
}

// The mark the press makes: a monster under the cursor - a target at its cell; else the cell under the cursor
bool markHere(partymarks::Mark& m) {
    m.map = readGameMap();
    if (m.map.empty()) return false;
    const uint32_t actor = pointedActor();
    const int cls = pointedClass();
    int x = 0, y = 0;
    const bool picked = lastPick(x, y);
    if (actor && cls >= 1001 && cls <= 3999) {
        m.kind = partymarks::Kind::Target;
        m.target = mobName(cls);
        for (const uapad::runtime::MonsterCell& c : uapad::runtime::monsterCells())
            if (c.id == actor) {
                x = c.x;
                y = c.y;
                m.x = x;
                m.y = y;
                return true;
            }
        if (!picked) return false;
    } else if (!picked) {
        return false;
    }
    m.x = x;
    m.y = y;
    return true;
}

}  // namespace

void setOn(bool on, unsigned codePage) {
    if (on != g.on)
        LOG_INFO("party marks: [interface] party_marks = %d - %s", on ? 1 : 0,
                 on ? "the middle button sends the party a mark, the party's marks drawn" : "none sent, none drawn");
    g.on = on;
    g.codePage = codePage ? codePage : 1251;
}

bool on() { return g.on; }

void packet(const packets::Event& e) {
    const auto* pc = std::get_if<packets::PartyChat>(&e);
    if (!g.on || !pc) return;
    const std::optional<partymarks::Mark> m = partymarks::parse(utf8(pc->text));
    if (!m) return;
    g.board.add(*m, GetTickCount64());
    if (g.heardTold < 20) {
        ++g.heardTold;
        LOG_INFO("party marks: %s's %s at %s %d, %d%s", m->from.c_str(),
                 m->kind == partymarks::Kind::Target ? "target" : "place", m->map.c_str(), m->x, m->y,
                 g.board.hidden(m->from) ? " - its marks hidden, not drawn" : "");
    }
}

bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& answer) {
    (void)wp;
    if (m == WM_MBUTTONUP && g.pressed) {  // its press was ours
        g.pressed = false;
        answer = 0;
        return true;
    }
    // the game's window sends no double clicks (no CS_DBLCLKS); the driver's own parts take a middle press over them
    // (window_input mouseButton), uaUI's windows not - asked here; the game's windows by the cursor's manager
    if (!g.on || m != WM_MBUTTONDOWN || !inGameWorld() || !cursorOverWorld() || uaui::over(game, m, lp)) return false;
    partymarks::Mark mark;
    if (!markHere(mark)) return false;
    g.pressed = true;
    answer = 0;
    const uint32_t own = read32(kOwnAccount);
    const std::string name = readOwnName();
    if (!own || name.empty() || !partywin::inParty(own)) {
        if (g.refusedTold++ < 5) LOG_INFO("party marks: the middle button - no party, no mark sent");
        return true;
    }
    if (!g.limiter.allow(GetTickCount64())) {
        if (g.refusedTold++ < 10) LOG_INFO("party marks: the middle button again too soon - not sent (1 in 1.5 s)");
        return true;
    }
    const std::string words = partymarks::line(mark, language());
    const std::string text = name + " : " + narrowed(widened(words, CP_UTF8), g.codePage);
    const bool sent = itemnet::sendOwn(partymarks::packet(text));
    if (g.sentTold < 20) {
        ++g.sentTold;
        LOG_INFO("party marks: «%s» to the party by our own packet 0x0108 - %s", words.c_str(),
                 sent ? "sent" : "not sent (no connection)");
    }
    return true;
}

std::vector<partymarks::Shown> here() {
    if (!g.on) return {};
    const std::string map = readGameMap();
    return map.empty() ? std::vector<partymarks::Shown>{} : g.board.live(map, GetTickCount64());
}

bool hidden(const std::string& name) { return g.board.hidden(name); }

void hide(const std::string& name, bool hiddenNow) {
    g.board.hide(name, hiddenNow);
    LOG_INFO("party marks: %s's marks %s", name.c_str(), hiddenNow ? "hidden (the party card's menu)" : "shown again");
}

uint32_t rgbOf(partymarks::Kind k) { return k == partymarks::Kind::Target ? 0xFF8A3D : 0x45B8FF; }

}  // namespace uagfx::win::partymarkswin
