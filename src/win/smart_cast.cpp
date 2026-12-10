#include "win/smart_cast.hpp"

#include <algorithm>
#include <string>

#include "core/smart_cast.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/ground_marks.hpp"
#include "win/log.hpp"
#include "win/party_panel.hpp"
#include "win/pick_hook.hpp"
#include "win/view3d.hpp"
#include "win/world_mouse.hpp"

namespace uagfx::win::smartcastwin {
namespace {

// The game mode (its class's vtable) waiting for a skill's target: its kind +0x3C4, the skill +0x3C8, its range
// +0x3CC, its level +0x3D0; the world +0xC4, its player +0x3C, whose SendMsg (vtable + 8) takes 0x29 (a target, the
// skill, the range) or 0x41 (the skill, a cell's x, y), then 0x5A (the level) - FUN_00562580's and FUN_005664d0's
constexpr uint32_t kModeClass = 0x69F388, kWait = 0x3C4, kSkill = 0x3C8, kRange = 0x3CC, kLevel = 0x3D0;
constexpr uint32_t kModeWorld = 0xC4, kPlayer = 0x3C, kOwnAccount = 0x771F7C;
constexpr uint32_t kWeight = 0x772048, kWeightMost = 0x772050;  // past 89 %: the game refuses (its message 0x133)
constexpr int kUseOn = 0x29, kUsePlace = 0x41, kUseLevel = 0x5A;
using ActorMsgFn = int(__attribute__((thiscall)) *)(uint32_t self, uint32_t sender, int msg, int a, int b, int c);

struct State {
    bool on = false;
    bool pressed = false;  // a key's first press went to the game just now
    bool ctrl = false, shift = false;
    smartcast::Wait before;
    uint32_t casts = 0;
    int told = 0, aimsTold = 0;
};
State g;

bool inExe(uint32_t f) { return f >= 0x401000 && f < 0x6A0000; }

// The game mode's wait now (none: kind 0); the mode, 0 not the game's
uint32_t waitNow(smartcast::Wait& w) {
    w = {};
    const uint32_t mode = readGameMode();
    if (!mode || read32(mode) != kModeClass) return 0;
    const int kind = int(read32(mode + kWait));
    if (kind < 1 || kind > 5) return mode;
    w.kind = kind;
    w.skill = int(read32(mode + kSkill));
    w.level = int(read32(mode + kLevel));
    return mode;
}

// The weight past 89 % of the most: the game's own press says why it will not (view3d castWaiting's rule)
bool overweight(int skill) {
    const int weight = int(read32(kWeight)), most = int(read32(kWeightMost));
    return skill != 10000 && most > 0 && weight * 100 / most > 89;
}

const char* waitWords(int kind) { return kind == 1 ? "a place" : kind == 2 ? "an enemy" : "a friend"; }

}  // namespace

void setOn(bool on) {
    if (on != g.on)
        LOG_INFO("smart cast: [interface] smart_cast = %d - %s", on ? 1 : 0,
                 on ? "a skill's key casts at once on what is under the cursor" : "the game's aim, as the game");
    g.on = on;
}

bool on() { return g.on; }

uint32_t casts() { return g.casts; }

int waitKind() {
    smartcast::Wait w;
    waitNow(w);
    return w.kind;
}

// uaRO.exe's window procedure (FUN_006541e0) on WM_KEYDOWN: FUN_004d96e0 by the key's VK (F1 0x70...: the bar's
// message 0x29, its first press alone, Ctrl not asked), then the battle mode's letters (FUN_004d8f10, by scan codes) -
// within this one call. Another message sent in it leaves the key's note alone
void beforeKey(UINT m, WPARAM wp, LPARAM lp) {
    (void)wp;
    if (m != WM_KEYDOWN) return;
    g.pressed = false;
    if (!g.on || ((lp >> 30) & 1)) return;  // a held key's repeats: the game takes none
    waitNow(g.before);
    g.ctrl = GetKeyState(VK_CONTROL) < 0;
    g.shift = GetKeyState(VK_SHIFT) < 0;
    g.pressed = true;
}

void afterKey(UINT m, WPARAM wp, LPARAM lp) {
    (void)wp;
    (void)lp;
    if (!g.pressed || m != WM_KEYDOWN) return;
    g.pressed = false;
    smartcast::Wait w;
    const uint32_t mode = waitNow(w);
    if (!mode || !smartcast::began(g.before, w) || view3dwin::active()) return;
    smartcast::Under u;
    u.member = partywin::hoveredMember();
    u.actor = pointedActor();
    u.actorClass = pointedClass();
    int x = 0, y = 0;
    u.cell = cursorOverWorld() && lastPick(x, y);
    u.x = x;
    u.y = y;
    const uint32_t own = read32(kOwnAccount);
    const smartcast::Choice c = smartcast::choose(w, u, own, g.ctrl, g.shift);
    const bool heavy = c.way != smartcast::Way::Game && overweight(w.skill);
    if (c.way == smartcast::Way::Game || heavy) {
        if (g.aimsTold < 10) {
            ++g.aimsTold;
            const char* why = g.ctrl ? "Ctrl held"
                              : heavy ? "the weight past 89 % (the game says it at the click)"
                                      : "nothing fit under the cursor, or a kind the game keeps";
            LOG_INFO("smart cast: skill %d Lv %d waits for %s - %s: the game's aim", w.skill, w.level,
                     waitWords(w.kind), why);
        }
        return;
    }
    std::string said;
    if (c.way == smartcast::Way::OnMember) {
        if (!partywin::castOnMember(c.id, said)) return;
    } else {
        const uint32_t world = read32(mode + kModeWorld), player = world ? read32(world + kPlayer) : 0;
        const uint32_t fn = player ? read32(read32(player) + 8) : 0;
        if (!inExe(fn)) return;
        const auto use = reinterpret_cast<ActorMsgFn>(uintptr_t(fn));
        if (c.way == smartcast::Way::OnActor) {
            use(player, 0, kUseOn, int(c.id), w.skill, int(read32(mode + kRange)));
            said = c.id == own ? "the character itself" : "the cursor's " + std::to_string(c.id);
        } else {
            use(player, 0, kUsePlace, w.skill, c.x, c.y);
            said = "the cell " + std::to_string(c.x) + ", " + std::to_string(c.y);
        }
        use(player, 0, kUseLevel, w.level, 0, 0);
    }
    groundmarks::cancelGameAim("Smart Cast cast it");  // the wait ended as after the game's own click
    ++g.casts;
    if (g.told < 20) {
        ++g.told;
        LOG_INFO("smart cast: skill %d Lv %d (%s) at once on %s", w.skill, w.level, waitWords(w.kind), said.c_str());
    }
}

}  // namespace uagfx::win::smartcastwin
