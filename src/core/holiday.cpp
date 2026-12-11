#include "core/holiday.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace uagfx::holiday {
namespace {

uint64_t mix(uint64_t x) {  // splitmix64's finish
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

float unit(uint64_t h, int k) {  // the k-th of a slot's numbers, 0-1
    return float(mix(h + uint64_t(k) * 0x632BE59BD9B4E019ull) >> 40) / float(1 << 24);
}

constexpr double kSlot = 0.5;      // a rocket may go up in each half second,
constexpr float kChance = 0.62f;   // so often at the show's height
constexpr double kNewYear = 600.0; // its first ten minutes
constexpr double kHourly = 60.0;   // «always»: each hour's first minute
constexpr double kEase = 8.0;      // seconds in and out

}  // namespace

bool on(int choice, int month, int day) {
    if (choice == kAlways) return true;
    if (choice == kNever) return false;
    return (month == 12 && day >= 15) || (month == 1 && day <= 15);
}

bool firstStarOn(int choice, int month, int day, int hour) {
    if (choice == kAlways) return true;
    if (choice == kNever) return false;
    return month == 12 && ((day == 24 && hour >= 12) || (day == 25 && hour < 12));
}

float fireworksAt(int choice, int month, int day, int hour, int minute, double second) {
    if (choice == kNever) return 0.0f;
    const double into = double(minute) * 60.0 + second;  // into the hour
    double length = 0.0;
    if (month == 1 && day == 1 && hour == 0)
        length = kNewYear;
    else if (choice == kAlways)
        length = kHourly;
    if (into <= 0.0 || into >= length) return 0.0f;
    const double s = std::min({1.0, into / kEase, (length - into) / kEase});
    return float(s * s * (3.0 - 2.0 * s));
}

std::vector<Burst> burstsAt(double unixSeconds, float strength) {
    std::vector<Burst> out;
    if (strength <= 0.0f) return out;
    const double alive = double(kRise + kLife);
    const int64_t last = int64_t(std::floor(unixSeconds / kSlot));
    const int64_t first = int64_t(std::floor((unixSeconds - alive) / kSlot)) - 1;
    for (int64_t s = last; s >= first && int(out.size()) < kMost; --s) {  // the newest first: the oldest left out
        const uint64_t h = mix(uint64_t(s) ^ 0xF17E3A11ull);
        if (unit(h, 0) >= strength * kChance) continue;
        Burst b;
        b.launch = double(s) * kSlot + double(unit(h, 1)) * kSlot * 0.8;
        const double age = unixSeconds - b.launch;
        if (age < 0.0 || age >= alive) continue;
        const float way = unit(h, 2) * 6.2831853f, away = 370.0f + unit(h, 3) * 300.0f;
        b.x = std::cos(way) * away;
        b.z = std::sin(way) * away;
        b.up = 120.0f + unit(h, 4) * 120.0f;
        b.radius = 30.0f + unit(h, 5) * 40.0f;
        b.screenX = 0.08f + unit(h, 6) * 0.84f;
        b.screenY = 0.1f + unit(h, 7) * 0.4f;
        b.palette = std::min(int(unit(h, 8) * float(kPalette)), kPalette - 1);
        out.push_back(b);
    }
    std::reverse(out.begin(), out.end());
    return out;
}

std::vector<Spark> sparksAt(const Burst& b, double now) {
    std::vector<Spark> out;
    const double age = now - b.launch;
    if (age < 0.0 || age >= double(kRise + kLife)) return out;
    if (age < double(kRise)) {  // the rocket
        const float t = float(age) / kRise;
        Spark r;
        r.y = b.up * (1.0f - t) * (1.0f - t);
        r.vy = -2.0f * b.up * (1.0f - t) / kRise;
        r.bright = 0.9f;
        out.push_back(r);
        return out;
    }
    const float s = float(age) - kRise, fade = s / kLife;
    const uint64_t seed = mix(uint64_t(int64_t(b.launch * 1000.0)) ^ 0xB0057ull);
    const float spread = 1.0f - std::exp(-3.0f * s), speed = 3.0f * std::exp(-3.0f * s);
    const float gravity = 0.35f * b.radius;  // units a second, a second
    const float turn = unit(seed, 0) * 6.2831853f;
    for (int i = 0; i < kSparks; ++i) {  // a sphere's even ways (Fibonacci's), turned by the burst's own angle
        const float k = (float(i) + 0.5f) / float(kSparks);
        const float dy = 1.0f - 2.0f * k, ring = std::sqrt(std::max(0.0f, 1.0f - dy * dy));
        const float a = float(i) * 2.3999632f + turn;
        const float dx = std::cos(a) * ring, dz = std::sin(a) * ring;
        const float r = b.radius * (0.9f + 0.2f * unit(seed, 1 + i));
        Spark p;
        p.x = dx * r * spread;
        p.y = dy * r * spread + 0.5f * gravity * s * s;
        p.z = dz * r * spread;
        p.vx = dx * r * speed;
        p.vy = dy * r * speed + gravity * s;
        p.vz = dz * r * speed;
        const float twinkle = fade > 0.55f ? 0.55f + 0.45f * std::fabs(std::sin(s * 40.0f + float(i) * 1.7f)) : 1.0f;
        p.bright = (1.0f - fade * fade) * twinkle;
        p.colour = i % 3 == 2 ? (b.palette + 3) % kPalette : b.palette;  // a third in a second colour
        out.push_back(p);
    }
    if (s < 0.25f) {  // the flash
        Spark f;
        f.size = 0.6f * b.radius;
        f.bright = 1.0f - s / 0.25f;
        f.colour = b.palette;
        out.push_back(f);
    }
    return out;
}

}  // namespace uagfx::holiday
