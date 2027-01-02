#include "core/circle_life.hpp"

#include <algorithm>
#include <cmath>

namespace uagfx::herocircle {
namespace {

constexpr float kFlinch = 330, kCastFor = 950, kGuardFor = 3800;
constexpr float kFlash = 260, kHealFor = 700, kCastLight = 800, kLevelFor = 1500, kBump = 420, kSlosh = 1600;

float fading(float since, float most) { return std::clamp(1 - since / most, 0.0f, 1.0f); }
float share(int now, int most) { return most > 0 ? std::clamp(float(now) / float(most), 0.0f, 1.0f) : 1.0f; }

}  // namespace

int Life::pictureOf(const Now& n, uint64_t now, bool motion) const {
    const Counts& c = n.pictures;
    if (c.all() <= 1) return 0;
    if (n.hpMost > 0 && n.hp <= 0) return c.all() - 1;
    const int ready = c.stand, hurt = ready + c.ready, cast = hurt + c.hurt;
    const float hit = since(now, hitAt_);
    if (hit < kFlinch && c.hurt > 0) return hurt + std::min(c.hurt - 1, int(hit / (kFlinch / float(c.hurt))));
    if (!motion) return 0;
    const float spell = since(now, castAt_);
    if (spell < kCastFor && c.cast > 0) return cast + std::min(c.cast - 1, int(spell / 160));
    if ((n.pose == 4 || since(now, fightAt_) < kGuardFor) && c.ready > 0)
        return ready + int(now / 170 % uint64_t(c.ready));
    if (c.stand < 3) return 0;
    const int at = int(now % 9000);
    return at > 5000 && at < 6300 ? 1 : at > 7300 && at < 8500 ? 2 : 0;
}

const Shown& Life::step(const Now& n, uint64_t now, bool motion) {
    Shown& s = shown_;
    const float hp = share(n.hp, n.hpMost), sp = share(n.sp, n.spMost);
    const bool dead = n.hpMost > 0 && n.hp <= 0;
    const int have = n.hpMost > 0 ? std::min(n.hp, n.hpMost) : n.hp;
    if (!begun_) begun_ = true, s.hp = s.lost = hp, s.sp = sp, stepAt_ = now, hp_ = have, hpMost_ = n.hpMost;
    const float ms = float(std::min<uint64_t>(60, now - stepAt_));
    stepAt_ = now;
    // another whole (a new level, an armour taken off): its share goes, nothing is lost or healed by it
    const float change = n.hpMost > 0 && n.hpMost == hpMost_ ? float(have - hp_) / float(n.hpMost) : 0;
    if (n.hpMost != hpMost_) stripe_ = false;
    hp_ = have, hpMost_ = n.hpMost;
    if (change < 0) {
        stripe_ = true;
        slosh_ = std::max(slosh_ * fading(since(now, lossAt_), kSlosh), std::min(1.0f, 0.25f - change * 5));
        lossAt_ = now;
        due_ -= change;
    } else if (change > 0.05f) {  // the rest of the body's own, a little at a time, is no healing
        healAt_ = now, heal_ = std::min(1.0f, change * 4);
    }
    if (due_ > 0) {
        // a blow's (its packet about the same time), not a poison's nor a skill's price: the character flinches, once
        // for blows one upon another
        if (since(now, struckAt_) < 1500 || n.pose == 6) {
            if (since(now, hitAt_) >= kFlinch) hitAt_ = now, hit_ = std::min(1.0f, 0.3f + due_ * 6);
            fightAt_ = now, due_ = 0;
        } else if (since(now, lossAt_) > 300) {
            due_ = 0;
        }
    }
    if (n.pose != pose_ && n.pose == 12) castAt_ = now;
    if (n.pose == 5 || n.pose == 10 || n.pose == 11 || n.pose == 12) fightAt_ = now;
    pose_ = n.pose;

    const auto glide = [&](float v, float to, float k) {
        return !motion || std::fabs(v - to) < 0.002f ? to : v + (to - v) * (1 - std::exp(-ms / k));
    };
    s.hp = glide(s.hp, hp, 90), s.sp = glide(s.sp, sp, 130);
    if (!motion || !stripe_ || s.lost < s.hp || s.lost < hp) s.lost = std::max(hp, motion ? s.hp : hp);
    else if (since(now, lossAt_) > 420) s.lost = std::max(hp, s.lost - ms * 0.00075f);
    s.lostShown = s.lost > s.hp + 0.004f ? 0.9f : 0.0f;

    s.low = n.low || dead;
    s.alarm = !n.low || dead ? 0 : motion ? 0.42f + 0.3f * float(std::sin(double(now) / 430)) : 0.5f;
    s.flash = hit_ * fading(since(now, hitAt_), kFlash);
    s.heal = heal_ * fading(since(now, healAt_), kHealFor);
    s.cast = fading(since(now, castAt_), kCastLight);
    s.gold = fading(since(now, levelAt_), kLevelFor);
    s.turn = s.gold > 0 ? float(std::fmod(double(now) / 1400, 6.283185307)) : 0;
    s.slosh = motion ? slosh_ * fading(since(now, lossAt_), kSlosh) : 0;
    s.bump = 1 + 0.22f * std::sin(3.14159265f * std::clamp(since(now, levelAt_) / kBump, 0.0f, 1.0f));
    s.picture = pictureOf(n, now, motion);
    s.moving = motion && s.hp > 0.002f && s.hp < 0.995f;
    s.ms = s.moving ? double(now) : 0;
    return s;
}

}  // namespace uagfx::herocircle
