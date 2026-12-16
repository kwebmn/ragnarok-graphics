#include "win/smart_cast.hpp"

#include <algorithm>
#include <string>

#include "core/char_status.hpp"
#include "core/heal_pick.hpp"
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
    bool healLowest = false;  // 3.0.27-beta.10 (#291)
    int healsTold = 0;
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

// 3.0.27-beta.10 (#291): [interface] heal_lowest - the party's most hurt in the wait's reach (the party panel's HP and
// cells, the character's own) gets the skill now, as smart cast casts it; false: none hurt or none known
bool healMostHurt(uint32_t mode, const smartcast::Wait& w, uint32_t own) {
    std::vector<healpick::Member> party = partywin::healMembers();
    party.erase(std::remove_if(party.begin(), party.end(), [](const healpick::Member& m) { return m.x < 0; }),
                party.end());
    int x = 0, y = 0, mapW = 0, mapH = 0;
    charstatus::Status st;
    if (!own || !readPlayerCell(x, y, mapW, mapH) || !readOwnStatus(st) || st.hpMost <= 0) return false;
    party.push_back({own, st.hp <= 0 ? 0 : int(int64_t(st.hp) * 100 / int64_t(st.hpMost)), x, y});
    const int reach = int(read32(mode + kRange));
    const uint32_t whom = healpick::whom(party, x, y, reach);
    if (!whom) return false;
    std::string said;
    if (whom == own) {
        const uint32_t world = read32(mode + kModeWorld), player = world ? read32(world + kPlayer) : 0;
        const uint32_t fn = player ? read32(read32(player) + 8) : 0;
        if (!inExe(fn)) return false;
        const auto use = reinterpret_cast<ActorMsgFn>(uintptr_t(fn));
        use(player, 0, kUseOn, int(own), w.skill, reach);
        use(player, 0, kUseLevel, w.level, 0, 0);
        said = "the character itself";
    } else if (!partywin::castOnMember(whom, said)) {
        return false;
    } else {
        said = "member " + std::to_string(whom) + ": " + said;
    }
    groundmarks::cancelGameAim("heal_lowest cast it");
    if (g.healsTold < 20) {
        ++g.healsTold;
        LOG_INFO("heal lowest: skill %d Lv %d on the party's most hurt within %d cells - %s", w.skill, w.level, reach,
                 said.c_str());
    }
    return true;
}

}  // namespace

void setOn(bool on) {
    if (on != g.on)
        LOG_INFO("smart cast: [interface] smart_cast = %d - %s", on ? 1 : 0,
                 on ? "a skill's key casts at once on what is under the cursor" : "the game's aim, as the game");
    g.on = on;
}

bool on() { return g.on; }

void setHealLowest(bool on) {  // 3.0.27-beta.10 (#291)
    if (on != g.healLowest)
        LOG_INFO("smart cast: [interface] heal_lowest = %d - %s", on ? 1 : 0,
                 on ? "Heal and Potion Pitcher from a key on the party's most hurt, no person under the cursor"
                    : "the heal keys as the game");
    g.healLowest = on;
}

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
    if ((!g.on && !g.healLowest) || ((lp >> 30) & 1)) return;  // a held key's repeats: the game takes none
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
    {  // 3.0.27-beta.10 (#291): heal_lowest - no person pointed at (a row, a character), not Shift on a monster
        const bool person = u.member != 0 || (u.actor != 0 && (u.actorClass < 45 || u.actorClass >= 4000));
        const bool monster = g.shift && u.actor != 0 && u.actorClass >= 1001 && u.actorClass <= 3999;
        if (g.healLowest && healpick::healing(w.skill) && !g.ctrl && !person && !monster && !overweight(w.skill) &&
            healMostHurt(mode, w, own))
            return;
    }
    if (!g.on) return;  // smart cast off: the game's aim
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
