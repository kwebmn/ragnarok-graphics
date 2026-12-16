#pragma once
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "pad/core/world/world.hpp"

namespace uapad {

// How far (in RO steps) a target may be: the right stick looks no further, and a target left further
// behind is dropped.
constexpr int kTargetReach = 15;
// 3.0.11-beta.253 (the owner: «теряется выбраный моб когда я от него убегаю, переключается на другого. а я отбегаю
// чтобы проатаковать и сново отбежать пока они за мной бегут»): a monster already fought or picked on purpose is kept
// this far - an archer running ahead of the ones chasing it; one only seen still needs kTargetReach
constexpr int kKeepReach = 24;
// 3.0.11-beta.257 (the NPC concept, stage 3; the owner: «3. ограничивать»): an NPC talked to this far - about the
// screen; uaRO's server takes a click on an NPC up to area_size 50 + 1 cells away (npc_checknear2), so no walk up
constexpr int kNpcReach = 20;

// 3.0.27-beta.10 (#291, RO Classic+'s «which monster comes next»; the owner 16.12 «можно», «приступай»): the rules of
// Tab and the auto-target ([interface] target_skip_taken, target_skip_plants, target_bosses_first; each off by
// default). Another player's monster: one that fought another player (WorldState::othersFight, not of `party`)
// within kTakenMs and neither we hit it nor it us within as long - left out; the plants and the mushrooms (plant)
// left out; the MVPs (`ranks` 2), then the bosses (1) before the rest, the hitting ones and the nearest within each
// 3.0.27-beta.11 (RO Classic+ idea 10; the owner 16.12 «можно сделать все»): [interface] target_skip_passive - the
// monsters that do not attack first (mob_db mode without 0x04: `passive` by class) left out unless we hit them or
// they hit us within kTakenMs; [interface] target_after_kill - the target killed: the nearest monster no other player
// fights chosen (Controller, not attacked)
struct TargetRules {
    bool skipTaken = false;
    bool skipPlants = false;
    bool bossesFirst = false;
    bool skipPassive = false;
    bool afterKill = false;
    bool any() const { return skipTaken || skipPlants || bossesFirst || skipPassive || afterKill; }
};
constexpr uint32_t kTakenMs = 10000;
struct TargetFilter {
    TargetRules rules;
    const std::unordered_map<uint16_t, int>* ranks = nullptr;  // a monster's class -> 1 a boss, 2 an MVP
    const std::vector<uint32_t>* party = nullptr;              // the party's accounts
    const std::unordered_set<uint16_t>* passive = nullptr;     // 3.0.27-beta.11: the classes that do not attack first
};
// uAthena's plants (mob_db mode 0x40) that are plants or mushrooms: 1078-1085, 1182 Thief Mushroom, 1750 Red Plant,
// 1934-1936 the flowers (the crystals, the chests, the eggs and the event ones there stay targets)
bool plant(int cls);

// Monsters we may target — within kTargetReach — nearest first: by straight-line distance, then RO steps,
// then id.
// Ids in `blacklistUntil` are skipped until nowMs reaches their deadline.
std::vector<uint32_t> targetCandidates(const WorldState& world, uint32_t nowMs,
                                       const std::unordered_map<uint32_t, uint32_t>& blacklistUntil,
                                       const TargetFilter* filter = nullptr);

// 3.0.24-beta.115 (the 3D combat concept: Tab «бьющие и потом ближайшие», the keys: who hits, else the nearest now):
// a monster that hit or attacked us within kHitMeMs is «hitting». The order: the monsters within kTargetReach, not
// blacklisted - the hitting ones first, each group by straight-line distance, then (`hurt`: id -> its HP per cent,
// the ones not in it last) the most hurt first, then id.
constexpr uint32_t kHitMeMs = 5000;
std::vector<uint32_t> targetOrder(const WorldState& world, uint32_t nowMs,
                                  const std::unordered_map<uint32_t, uint32_t>& blacklistUntil,
                                  const std::unordered_map<uint32_t, int>* hurt = nullptr,
                                  const TargetFilter* filter = nullptr);
// The monsters hitting us within kKeepReach (the blacklist not asked), nearest first, then id
std::vector<uint32_t> hittingMe(const WorldState& world, uint32_t nowMs);

// How well monster `id` matches the map direction (dirX, dirY) (+y north, any length): degrees off the
// direction plus 2 per cell of distance, lower is better. Nothing when it is more than 45 degrees off,
// more than kTargetReach away, on our own cell or unknown.
// 3.0.11-beta.257: `reach` - kNpcReach for an NPC
std::optional<double> aimScore(const WorldState& world, uint32_t nowMs, uint32_t id, double dirX, double dirY,
                               int reach = kTargetReach);

// The monster the player points at: the lowest aimScore (ties by id) among monsters that are not
// blacklisted, or 0.
uint32_t pickInDirection(const WorldState& world, uint32_t nowMs, double dirX, double dirY,
                         const std::unordered_map<uint32_t, uint32_t>& blacklistUntil);

// 0.7: the NPC to talk to - within kTargetReach, the nearest by straight-line distance, or with a direction
// (+y north, not zero) the one it points at best (aimScore); 0 when there is none.
uint32_t pickNpc(const WorldState& world, uint32_t nowMs, double dirX = 0, double dirY = 0);

// True when nothing of ours has landed on `target` for giveUpMs, counting from the start of the
// attack or from our last hit, whichever is later.
bool shouldGiveUp(const WorldState& world, uint32_t target, uint32_t attackSinceMs, uint32_t nowMs, uint32_t giveUpMs);

}  // namespace uapad
