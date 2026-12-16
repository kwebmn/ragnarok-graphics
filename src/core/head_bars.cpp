#include "core/head_bars.hpp"

#include <algorithm>

namespace uagfx::headbars {

bool shown(const Vitals& v, bool self, const Switches& on) {
    if (!(self ? on.self : on.party) || v.hp < 0 || v.hpMost <= 0) return false;
    if (!on.hideFull) return true;
    bool full = v.hp >= v.hpMost;
    if (self && v.spMost > 0) full = full && v.sp >= v.spMost;
    return !full;
}

namespace {
float share(int now, int most) { return most > 0 && now > 0 ? std::clamp(float(now) / float(most), 0.0f, 1.0f) : 0; }
}  // namespace

Bars place(const Vitals& v, bool self, float feetX, float feetY, float tall, int screenHeight, float scale,
           const Switches& on) {
    // the game's own bar's size at 1080 lines (60 px wide), as the monsters' bars (core/mob_hp) are sized
    const float k = std::max(0.6f, float(screenHeight) / 1080.0f) * (scale > 0 ? scale : 1.0f);
    const float edge = std::max(1.0f, k), gap = std::max(1.0f, k);
    Bars b;
    b.hp.w = 60 * k, b.hp.h = 5 * k;
    if (self) b.sp.w = b.hp.w, b.sp.h = 3 * k;
    const float inner = b.hp.h + (self ? gap + b.sp.h : 0);
    b.frame.w = b.hp.w + 2 * edge, b.frame.h = inner + 2 * edge;
    b.frame.x = feetX - b.frame.w / 2;
    b.frame.y = feetY - tall - 4 * k - b.frame.h;
    b.hp.x = b.frame.x + edge, b.hp.y = b.frame.y + edge;
    b.hpFill = b.hp;
    b.hpFill.w = b.hp.w * share(v.hp, v.hpMost);
    b.hpRgb = hpColour(v.hp, v.hpMost);
    if (self) {
        b.sp.x = b.hp.x, b.sp.y = b.hp.y + b.hp.h + gap;
        b.spFill = b.sp;
        b.spFill.w = b.sp.w * share(v.sp, v.spMost);
    }
    if (on.ticks)
        for (int i = 1; i < 10; ++i) b.ticks.push_back(b.hp.x + b.hp.w * float(i) / 10);
    if (on.numbers && v.hp >= 0 && v.hpMost > 0) {
        b.words = numbers(v.hp, v.hpMost);
        b.wordsBox.w = 140 * k, b.wordsBox.h = 13 * k;
        b.wordsBox.x = feetX - b.wordsBox.w / 2;
        b.wordsBox.y = b.frame.y - k - b.wordsBox.h;
    }
    return b;
}

std::string numbers(int hp, int most) { return std::to_string(hp) + " / " + std::to_string(most); }

uint32_t hpColour(int hp, int most) { return most > 0 && int64_t(hp) * 4 <= int64_t(most) ? kRed : kGreen; }

}  // namespace uagfx::headbars
