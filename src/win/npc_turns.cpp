#include "win/npc_turns.hpp"

#include <windows.h>

#include <cstring>

#include "core/bytes.hpp"
#include "core/npc_turns.hpp"
#include "pad/core/proto/c2s.hpp"
#include "win/game_memory.hpp"
#include "win/item_net.hpp"
#include "win/log.hpp"
#include "win/npc_windows.hpp"

namespace uagfx::win::npcturnswin {
namespace {

using namespace npcwindows;
using npcturns::Wait;

constexpr int kMostTold = 20;

struct State {
    npcturns::Turns turns;
    uint32_t page = 0;  // the window of the words whose page was to be turned, held back while another's words come
    int told = 0;
};
State g;

// Whether the window what waits is answered in is open
bool held() {
    const uint32_t say = kSay.now();
    switch (g.turns.wait()) {
        case Wait::Next: return say && int(read32(say + kDefaultButton)) == kBtnNext;
        case Wait::Close: return say && int(read32(say + kDefaultButton)) == kBtnClose;
        case Wait::Menu: return kMenu.now() != 0;
        case Wait::Number: return kNumber.now() != 0;
        case Wait::Line: return kLine.now() != 0;
        case Wait::None: break;
    }
    return false;
}

void close(uint32_t npc, const char* why) {
    const bool sent = itemnet::sendOwn(uapad::buildNpcClose(npc));
    if (g.told++ < kMostTold)
        LOG_INFO("npc: %s - the server is told the talk with %u is closed%s", why, npc, sent ? "" : " (NOT sent)");
}

// After the game has read the packets before: the page turned back to, the window's buttons the one's who waits
void settle() {
    const uint32_t say = kSay.now();
    if (g.page && g.page == say) write32(say + kNewPage, 1);
    g.page = 0;
    if (say && held() && read32(say + kSayNpc) != g.turns.npc()) write32(say + kSayNpc, g.turns.npc());
}

Wait waitOf(uint16_t id) {
    switch (id) {
        case 0x00B5: return Wait::Next;
        case 0x00B7: return Wait::Menu;
        case 0x0142: return Wait::Number;
        case 0x01D4: return Wait::Line;
        case 0x00B6: return Wait::Close;
        default: return Wait::None;
    }
}

}  // namespace

bool packet(uint16_t id, uint8_t* packet) {
    if (id == 0x0073 || id == 0x0091 || id == 0x0092) {  // a login, a map: the server holds no talk over it
        g.turns.forget();
        g.page = 0;
        return true;
    }
    const Wait what = waitOf(id);
    const bool words = id == 0x00B4;
    if (!words && what == Wait::None) return true;
    settle();
    uint8_t* const at = packet + (words || what == Wait::Menu ? 4 : 2);  // after its length, where it has one
    const uint32_t npc = bytes::rd32(at), before = g.turns.npc();
    if (!words && what != Wait::Close) {
        g.turns.waits(what, npc);
        if (before && before != npc && g.told++ < kMostTold)
            LOG_INFO("npc: %u asks while %u waits for an answer - the server goes on with it alone", npc, before);
        return true;
    }
    const uint32_t say = kSay.now();
    const bool open = held();
    const npcturns::Turn t = words ? g.turns.words(npc, open, say != 0) : g.turns.ends(npc, open, say != 0);
    if (t.as) std::memcpy(at, &t.as, sizeof t.as);
    if (t.aside && say && read32(say + kNewPage)) {
        write32(say + kNewPage, 0);
        g.page = say;
    }
    if (t.aside && g.told++ < kMostTold)
        LOG_INFO("npc: %u speaks while %u waits for an answer - its words added to the page", npc, before);
    if (t.closed) close(t.closed, before ? "it is over beside the talk that waits" : "over with no words to close");
    return !t.hidden;
}

void answered(uint32_t npc) { g.turns.answered(npc); }

void frame() {
    if (!inGameWorld()) return;
    settle();
    if (const uint32_t npc = g.turns.lost(held(), GetTickCount64()))
        close(npc, "waits for an answer with no window left to give it in");
}

}  // namespace uagfx::win::npcturnswin
