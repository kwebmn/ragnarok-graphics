#include "pad/core/logic/targeting.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace uapad {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kAimConeDeg = 45.0;
constexpr double kAimPerCell = 2.0;

bool blacklisted(const std::unordered_map<uint32_t, uint32_t>& blacklistUntil, uint32_t id, uint32_t nowMs) {
    auto bl = blacklistUntil.find(id);
    return bl != blacklistUntil.end() && int32_t(nowMs - bl->second) < 0;
}

bool recent(std::optional<uint32_t> ms, uint32_t nowMs) {
    return ms && int32_t(nowMs - *ms) < int32_t(kTakenMs);
}

// 3.0.27-beta.10: the filter's rules leave monster `id` out
bool leftOut(const WorldState& world, uint32_t id, const Actor& a, uint32_t nowMs, const TargetFilter* f) {
    if (!f) return false;
    if (f->rules.skipPlants && plant(a.cls)) return true;
    // 3.0.27-beta.11 (idea 10): a monster that does not attack first, unless it fights us
    if (f->rules.skipPassive && f->passive && f->passive->count(a.cls) != 0 && !recent(world.lastHitMs(id), nowMs) &&
        !recent(world.hitMeMs(id), nowMs))
        return true;
    if (!f->rules.skipTaken) return false;
    const std::optional<WorldState::Fight> fight = world.othersFight(id);
    if (!fight || !recent(fight->ms, nowMs)) return false;
    if (f->party && std::find(f->party->begin(), f->party->end(), fight->player) != f->party->end()) return false;
    return !recent(world.lastHitMs(id), nowMs) && !recent(world.hitMeMs(id), nowMs);
}

// 3.0.27-beta.10: 0 an MVP, 1 a boss, 2 the rest with bossesFirst on; 0 for all with it off
int rankKey(const Actor& a, const TargetFilter* f) {
    if (!f || !f->rules.bossesFirst || !f->ranks) return 0;
    const auto it = f->ranks->find(a.cls);
    const int rank = it != f->ranks->end() ? it->second : 0;
    return rank >= 2 ? 0 : rank == 1 ? 1 : 2;
}

}  // namespace

bool plant(int cls) {
    return (cls >= 1078 && cls <= 1085) || cls == 1182 || cls == 1750 || (cls >= 1934 && cls <= 1936);
}

std::vector<uint32_t> targetCandidates(const WorldState& world, uint32_t nowMs,
                                       const std::unordered_map<uint32_t, uint32_t>& blacklistUntil,
                                       const TargetFilter* filter) {
    const Cell me = world.selfPos(nowMs);
    std::vector<std::tuple<int, int, int, uint32_t>> scored;  // rank, squared straight-line distance, RO steps, id
    for (const auto& entry : world.actors()) {
        const uint32_t id = entry.first;
        if (!world.isMonster(entry.second)) continue;
        if (blacklisted(blacklistUntil, id, nowMs)) continue;
        if (leftOut(world, id, entry.second, nowMs, filter)) continue;
        auto pos = world.actorPos(id, nowMs);
        if (!pos) continue;
        const int steps = cellDistance(me, *pos);
        if (steps > kTargetReach) continue;  // the server shows monsters well off the screen (area_size 35)
        const int dx = pos->x - me.x;
        const int dy = pos->y - me.y;
        scored.emplace_back(rankKey(entry.second, filter), dx * dx + dy * dy, steps, id);
    }
    std::sort(scored.begin(), scored.end());
    std::vector<uint32_t> ids;
    ids.reserve(scored.size());
    for (const auto& s : scored) ids.push_back(std::get<3>(s));
    return ids;
}

namespace {

bool hitting(const WorldState& world, uint32_t id, uint32_t nowMs) {
    const std::optional<uint32_t> hit = world.hitMeMs(id);
    if (!hit) return false;
    const int32_t ago = int32_t(nowMs - *hit);
    return ago >= 0 && uint32_t(ago) <= kHitMeMs;
}

}  // namespace

std::vector<uint32_t> targetOrder(const WorldState& world, uint32_t nowMs,
                                  const std::unordered_map<uint32_t, uint32_t>& blacklistUntil,
                                  const std::unordered_map<uint32_t, int>* hurt, const TargetFilter* filter) {
    const Cell me = world.selfPos(nowMs);
    // rank (3.0.27-beta.10), not hitting (0 / 1), squared straight-line distance, HP per cent (101 not known), id
    std::vector<std::tuple<int, int, int, int, uint32_t>> scored;
    for (const auto& [id, actor] : world.actors()) {
        if (!world.isMonster(actor) || blacklisted(blacklistUntil, id, nowMs)) continue;
        if (leftOut(world, id, actor, nowMs, filter)) continue;
        const std::optional<Cell> pos = world.actorPos(id, nowMs);
        if (!pos || cellDistance(me, *pos) > kTargetReach) continue;
        const int dx = pos->x - me.x, dy = pos->y - me.y;
        int hp = 0;
        if (hurt) {
            const auto h = hurt->find(id);
            hp = h != hurt->end() ? h->second : 101;
        }
        scored.emplace_back(rankKey(actor, filter), hitting(world, id, nowMs) ? 0 : 1, dx * dx + dy * dy, hp, id);
    }
    std::sort(scored.begin(), scored.end());
    std::vector<uint32_t> ids;
    ids.reserve(scored.size());
    for (const auto& s : scored) ids.push_back(std::get<4>(s));
    return ids;
}

std::vector<uint32_t> hittingMe(const WorldState& world, uint32_t nowMs) {
    const Cell me = world.selfPos(nowMs);
    std::vector<std::pair<int, uint32_t>> scored;  // squared straight-line distance, id
    for (const auto& [id, actor] : world.actors()) {
        if (!world.isMonster(actor) || !hitting(world, id, nowMs)) continue;
        const std::optional<Cell> pos = world.actorPos(id, nowMs);
        if (!pos || cellDistance(me, *pos) > kKeepReach) continue;
        const int dx = pos->x - me.x, dy = pos->y - me.y;
        scored.emplace_back(dx * dx + dy * dy, id);
    }
    std::sort(scored.begin(), scored.end());
    std::vector<uint32_t> ids;
    ids.reserve(scored.size());
    for (const auto& s : scored) ids.push_back(s.second);
    return ids;
}

std::optional<double> aimScore(const WorldState& world, uint32_t nowMs, uint32_t id, double dirX, double dirY,
                               int most) {
    auto pos = world.actorPos(id, nowMs);
    const double len = std::hypot(dirX, dirY);
    if (!pos || len == 0) return std::nullopt;
    const Cell me = world.selfPos(nowMs);
    const int reach = cellDistance(me, *pos);
    if (reach == 0 || reach > most) return std::nullopt;
    const double dx = pos->x - me.x;
    const double dy = pos->y - me.y;
    const double dist = std::hypot(dx, dy);
    const double cosOff = std::clamp((dx * dirX + dy * dirY) / (dist * len), -1.0, 1.0);
    const double off = std::acos(cosOff) * 180.0 / kPi;
    if (off > kAimConeDeg) return std::nullopt;
    return off + kAimPerCell * dist;
}

uint32_t pickInDirection(const WorldState& world, uint32_t nowMs, double dirX, double dirY,
                         const std::unordered_map<uint32_t, uint32_t>& blacklistUntil) {
    uint32_t best = 0;
    double bestScore = 0;
    for (const auto& entry : world.actors()) {
        const uint32_t id = entry.first;
        if (!world.isMonster(entry.second) || blacklisted(blacklistUntil, id, nowMs)) continue;
        auto score = aimScore(world, nowMs, id, dirX, dirY);
        if (!score) continue;
        if (best == 0 || *score < bestScore || (*score == bestScore && id < best)) {
            best = id;
            bestScore = *score;
        }
    }
    return best;
}

uint32_t pickNpc(const WorldState& world, uint32_t nowMs, double dirX, double dirY) {
    const Cell me = world.selfPos(nowMs);
    const bool aimed = dirX != 0 || dirY != 0;
    uint32_t best = 0;
    double bestScore = 0;
    for (const auto& entry : world.actors()) {
        const uint32_t id = entry.first;
        if (!world.isNpc(entry.second)) continue;
        auto pos = world.actorPos(id, nowMs);
        if (!pos || cellDistance(me, *pos) > kNpcReach) continue;  // 3.0.11-beta.257: was kTargetReach
        std::optional<double> score = std::hypot(double(pos->x - me.x), double(pos->y - me.y));
        if (aimed) score = aimScore(world, nowMs, id, dirX, dirY, kNpcReach);
        if (!score) continue;
        if (best == 0 || *score < bestScore || (*score == bestScore && id < best)) {
            best = id;
            bestScore = *score;
        }
    }
    return best;
}

bool shouldGiveUp(const WorldState& world, uint32_t target, uint32_t attackSinceMs, uint32_t nowMs, uint32_t giveUpMs) {
    uint32_t ref = attackSinceMs;
    if (auto hit = world.lastHitMs(target); hit && int32_t(*hit - ref) > 0) ref = *hit;
    return nowMs - ref >= giveUpMs;
}

}  // namespace uapad
