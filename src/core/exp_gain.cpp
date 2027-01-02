#include "core/exp_gain.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/char_block.hpp"
#include "core/own_ground.hpp"

namespace uagfx::expgain {
namespace {

constexpr size_t kMostWaiting = 64;  // the gains and the kills not paired yet

// The feet on the screen of this view; false: behind the eye
bool onScreen(const float feet[3], const float view[12], const camera::Projection& p, own_ground::Tl2& out) {
    const float c[3] = {feet[0] * view[0] + feet[1] * view[3] + feet[2] * view[6] + view[9],
                        feet[0] * view[1] + feet[1] * view[4] + feet[2] * view[7] + view[10],
                        feet[0] * view[2] + feet[1] * view[5] + feet[2] * view[8] + view[11]};
    return own_ground::placeView(p, c, out) && out.rhw > 0 && std::isfinite(out.x) && std::isfinite(out.y);
}

// The middle of so many monsters' places and so many others'
Place middle(const Place& a, int an, const Place& b, int bn) {
    if (a.world != b.world) return a.world ? a : b;  // the one that stays by its place as the camera goes on
    const float t = float(bn) / float(an + bn);
    const auto mix = [&](float from, float to) { return from + (to - from) * t; };
    Place m = a;
    m.x = mix(a.x, b.x), m.y = mix(a.y, b.y);
    for (int i = 0; i < 3; ++i) m.feet[i] = mix(a.feet[i], b.feet[i]);
    m.dx = mix(a.dx, b.dx), m.dy = mix(a.dy, b.dy), m.rhw = mix(a.rhw, b.rhw);
    return m;
}

}  // namespace

Place placeOf(const float feet[3], float x, float y, const float view[12], const camera::Projection& p) {
    Place at;
    at.x = x, at.y = y;
    own_ground::Tl2 on{};
    if (!onScreen(feet, view, p, on)) return at;
    at.world = true;
    std::copy(feet, feet + 3, at.feet);
    at.dx = x - on.x, at.dy = y - on.y, at.rhw = on.rhw;
    return at;
}

bool seenAt(const Place& at, const float view[12], const camera::Projection& p, float& x, float& y) {
    x = at.x, y = at.y;
    if (!at.world) return true;
    own_ground::Tl2 on{};
    if (!onScreen(at.feet, view, p, on)) return false;
    const float nearer = std::clamp(on.rhw / at.rhw, 0.2f, 5.0f);
    x = on.x + at.dx * nearer, y = on.y + at.dy * nearer;
    return true;
}

void Tracker::hit(uint32_t target, uint64_t shownAt) {
    if (hit_.size() > 256) hit_.clear();
    uint64_t& at = hit_[target];
    at = std::max(at, shownAt);
}

bool Tracker::died(uint32_t id, uint64_t* shownAt) {
    const auto it = hit_.find(id);
    if (it == hit_.end()) return false;
    if (shownAt) *shownAt = it->second;
    hit_.erase(it);
    return true;
}

void Tracker::killedAt(const Place& at, uint64_t ms, uint64_t shownAt) {
    kills_.push_back(Kill{at, ms, std::clamp(shownAt, ms, ms + kSwingMostMs), killTurn_ = ++turn_});
    if (kills_.size() > kMostWaiting) kills_.erase(kills_.begin());
}

void Tracker::gained(bool job, uint32_t value, uint64_t ms) {
    if (!value) return;
    // 3.0.29-beta.77: the server says a kill's base, its job, then its death (uAthena status.c: mob_dead before the
    // 0x0080) - after a death, or with this kind told already, another kill's begins
    const bool another = gains_.empty() || gains_.back().has[job] || gains_.back().turn < killTurn_;
    if (another && gains_.size() < kMostWaiting) gains_.push_back(Heard{Gain{0, 0, ms}, {}, ++turn_});
    Heard& h = gains_.back();
    h.has[job] = true;
    (job ? h.gain.job : h.gain.base) += value;
}

void Tracker::show(const Gain& g, const Kill* k) {
    if (k) floaters_.push_back(Floater{k->place, g.base, g.job, g.ms});  // g.ms: when it shows
    if (label_.ms && g.ms - label_.ms < 600) {  // one more right after: added up
        label_.base += g.base;
        label_.job += g.job;
        label_.ms = g.ms;
    } else {
        label_ = Label{g.base, g.job, g.ms};
    }
}

// 3.0.29-beta.77: a whole pile dead of one skill - one number of them all, told before it comes into sight;
// 3.0.29-beta.78: those whose numbers would lie one upon another, in the middle of their monsters
void Tracker::gather(const RoomOf& room) {
    const auto roomOf = [&](const Floater& f) { return room ? room(f.base, f.job) : Room{}; };
    std::vector<Room> rooms;
    for (const Floater& f : floaters_) rooms.push_back(roomOf(f));
    for (size_t i = 0; i < floaters_.size(); ++i)
        for (size_t j = i + 1; j < floaters_.size();) {
            Floater& a = floaters_[i];
            const Floater& b = floaters_[j];
            if ((a.ms > b.ms ? a.ms - b.ms : b.ms - a.ms) >= kPileMs ||
                std::fabs(a.at.x - b.at.x) >= (rooms[i].across + rooms[j].across) / 2 ||
                std::fabs(a.at.y - b.at.y) >= (rooms[i].down + rooms[j].down) / 2) {
                ++j;
                continue;
            }
            a.at = middle(a.at, a.kills, b.at, b.kills);
            a.base += b.base, a.job += b.job, a.kills += b.kills;
            floaters_.erase(floaters_.begin() + long(j));
            rooms.erase(rooms.begin() + long(j));
            rooms[i] = roomOf(a);
            i = 0, j = 1;  // wider now, and elsewhere: it may meet others
        }
    if (floaters_.size() > kMostShown) floaters_.erase(floaters_.begin(), floaters_.end() - long(kMostShown));
}

// The gains and their kills, the nearest in time first. Of those that came together the order tells: a death comes
// right after its experience (a mate's share told before it has no death of its own here)
void Tracker::pair() {
    for (;;) {
        size_t gain = 0, kill = 0;
        uint64_t least = ~0ull;
        for (size_t g = 0; g < gains_.size(); ++g)
            for (size_t k = 0; k < kills_.size(); ++k) {
                const Heard& a = gains_[g];
                const Kill& b = kills_[k];
                const uint64_t gap = b.ms > a.gain.ms ? b.ms - a.gain.ms : a.gain.ms - b.ms;
                if (gap > kPairMs) continue;
                const bool after = b.turn > a.turn;
                const uint64_t apart = (gap <= kAtOnceMs ? 0 : gap) << 33 | uint64_t(!after) << 32 |
                                       (after ? b.turn - a.turn : a.turn - b.turn);
                if (apart < least) least = apart, gain = g, kill = k;
            }
        if (least == ~0ull) return;
        const Gain& g = gains_[gain].gain;
        due_.push_back(Due{g, kills_[kill], true, std::max(g.ms, kills_[kill].at)});
        gains_.erase(gains_.begin() + long(gain));
        kills_.erase(kills_.begin() + long(kill));
    }
}

void Tracker::step(uint64_t ms, const RoomOf& room) {
    pair();
    for (size_t i = 0; i < gains_.size();) {  // no kill of the character's: alone
        const Gain g = gains_[i].gain;
        if (ms - g.ms < kGainWaitMs) {
            ++i;
            continue;
        }
        due_.push_back(Due{g, Kill{}, false, g.ms});
        gains_.erase(gains_.begin() + long(i));
    }
    bool another = false;  // number over a monster
    for (size_t i = 0; i < due_.size();) {  // 3.0.11-beta.246: when the game shows the death
        if (ms < due_[i].at) {
            ++i;
            continue;
        }
        Due d = due_[i];
        due_.erase(due_.begin() + long(i));
        d.gain.ms = d.at;
        show(d.gain, d.killed ? &d.kill : nullptr);
        another |= d.killed;
    }
    if (another) gather(room);
    kills_.erase(std::remove_if(kills_.begin(), kills_.end(), [&](const Kill& k) { return ms - k.ms > kPairMs; }),
                 kills_.end());
    floaters_.erase(std::remove_if(floaters_.begin(), floaters_.end(),
                                   [&](const Floater& f) { return ms - f.ms >= kKeptMs; }),
                    floaters_.end());
    if (label_.ms && ms - label_.ms >= kLabelMs) label_ = Label{};
}

Gain Tracker::waiting() const {
    Gain all;
    for (const Heard& h : gains_) all.base += h.gain.base, all.job += h.gain.job;
    for (const Due& d : due_) all.base += d.gain.base, all.job += d.gain.job;
    return all;
}

void Tracker::reset() { *this = Tracker{}; }

float rise(const Floater& f, uint64_t ms) {
    const float t = std::clamp(float(ms - f.ms) / float(kFloatMs), 0.0f, 1.0f);
    return kRise * (1 - (1 - t) * (1 - t));  // quick first, slowing
}

float opacity(uint64_t at, uint64_t ms, uint64_t whole, uint64_t fade) {
    if (ms < at) return 1;
    const uint64_t age = ms - at;
    if (age >= whole) return 0;
    if (age + fade <= whole) return 1;
    return float(whole - age) / float(fade);
}

std::string text(long long base, long long job, char decimal, double baseOfLevel, double jobOfLevel) {
    const auto part = [&](double share) -> std::string {
        if (share < 0) return {};
        char buf[32];
        std::snprintf(buf, sizeof buf, share * 100 >= 10 ? " (%.1f\xC2\xA0%%)" : " (%.2f\xC2\xA0%%)", share * 100);
        std::string out = buf;
        for (char& c : out)
            if (c == '.') c = decimal;
        return out;
    };
    std::string out;
    if (base > 0) out += "+" + charblock::grouped(base) + " Base" + part(baseOfLevel);
    if (job > 0) out += (out.empty() ? "" : " \xC2\xB7 ") + ("+" + charblock::grouped(job) + " Job" + part(jobOfLevel));
    return out;
}

}  // namespace uagfx::expgain
