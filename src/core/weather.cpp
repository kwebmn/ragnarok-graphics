#include "core/weather.hpp"

#include <algorithm>
#include <cmath>

#include "core/climate.hpp"
#include "core/outdoors.hpp"

namespace uagfx::weather {
namespace {

bool starts(const std::string& s, const char* prefix) {
    return s.compare(0, std::char_traits<char>::length(prefix), prefix) == 0;
}

}  // namespace

Kind of(const std::string& map) {
    if (map == "xmas" || map == "xmas_fild01") return Kind::Snow;  // Lutie: its town and its field
    if (desert(map)) return Kind::Sand;
    if (!outdoors(map)) return Kind::None;
    if (map == "payon" || starts(map, "pay_fild")) return Kind::Leaves;
    if (map == "niflheim" || starts(map, "nif_fild") || map == "einbroch" || starts(map, "ein_fild")) return Kind::Rain;
    return Kind::None;
}

Kind chosen(int choice, const std::string& map) {
    static const Kind kKinds[kWeathers] = {Kind::None, Kind::None, Kind::Rain, Kind::Snow, Kind::Leaves, Kind::Sand};
    if (choice <= kWeatherAuto || choice >= kWeathers) return of(map);
    return outdoors(map) ? kKinds[choice] : Kind::None;
}

bool hidesGameEffect(Kind sky, bool shown, int effectId) { return shown && sky == Kind::Snow && effectId == 162; }

QuadCells quadCells(int kind, float width, float height) {
    QuadCells q;
    if (!(width > 0.0f && height > 0.0f)) return q;
    const float side = kind == 1 ? 36.0f : kind == 2 ? 22.0f : kind == 3 ? 110.0f : kind == 4 ? 60.0f : 80.0f;
    for (int layer = 0; layer < 3; ++layer) {
        const float cell = side * (0.6f + 0.5f * float(layer));
        const uint32_t across = uint32_t(std::ceil(width / cell)) + 2, down = uint32_t(std::ceil(height / cell)) + 2;
        q.across[layer] = across;
        q.count[layer] = across * down;
    }
    return q;
}

namespace {

// 3.0.25-beta.5: the sandstorm's schedule made one for the winter's too - a span's burst of `length` seconds starts
// somewhere in its span of `every` (the span's number hashed; `salt` a schedule's own), the whole of it within it
double burstStart(double slot, int every, double length, uint32_t salt) {
    uint32_t h = (uint32_t(int64_t(slot)) ^ salt) * 2654435761u;
    h = (h ^ (h >> 15)) * 2246822519u;
    h ^= h >> 13;
    return slot * double(every) + double(h % 10000u) / 10000.0 * (double(every) - length);
}

float burstAt(double unixSeconds, int every, int rise, int hold, uint32_t salt) {
    const double length = double(2 * rise + hold);
    const double into = unixSeconds - burstStart(std::floor(unixSeconds / double(every)), every, length, salt);
    if (into <= 0.0 || into >= length) return 0.0f;
    const double up = std::min(into, length - into) / double(rise);
    const float s = float(std::min(up, 1.0));
    return s * s * (3.0f - 2.0f * s);
}

constexpr uint32_t kSnowSalt = 0x5A17u, kBlizzardSalt = 0xB112u, kFlurrySalt = 0xF1u;  // 3.0.25-beta.15

}  // namespace

float snowfallAt(double unixSeconds) { return burstAt(unixSeconds, kSnowEvery, kSnowRise, kSnowHold, kSnowSalt); }

double snowfallStart(double unixSeconds) {
    return burstStart(std::floor(unixSeconds / double(kSnowEvery)), kSnowEvery, double(2 * kSnowRise + kSnowHold),
                      kSnowSalt);
}

double untilSnowfall(double unixSeconds) {
    const double start = snowfallStart(unixSeconds);
    if (unixSeconds < start) return start - unixSeconds;
    if (unixSeconds < start + double(2 * kSnowRise + kSnowHold)) return 0.0;
    return snowfallStart(unixSeconds + double(kSnowEvery)) - unixSeconds;
}

float blizzardAt(double unixSeconds) {
    return burstAt(unixSeconds, kBlizzardEvery, kBlizzardRise, kBlizzardHold, kBlizzardSalt);
}

Kind seasonal(Kind k, const std::string& map, int month) {
    if (climate::snowIn(climate::of(map), month) <= 0.0f) return k;
    return k == Kind::Rain ? Kind::Snow : k == Kind::Leaves ? Kind::None : k;
}

Kind drawnKind(int choice, const std::string& map, int month, bool seasonal) {
    const Kind k = chosen(choice, map);
    return seasonal && (choice <= kWeatherAuto || choice >= kWeathers) ? weather::seasonal(k, map, month) : k;
}

Now now(Kind mapKind, bool snowfall, bool blizzard, bool snowLies, bool heavy, double unixSeconds, float flurry) {
    Now n;
    n.kind = mapKind;
    float storm = 1.0f;  // how much of a blizzard the snow carries: the map's own whole, the schedule's by its fall
    if (mapKind == Kind::None && snowLies) {
        const float fall = snowfall ? snowfallAt(unixSeconds) : 0.0f;
        const float amount = std::max(fall, std::max(flurry, 0.0f));
        if (amount > 0.0f) {
            n.kind = Kind::Snow;
            n.amount = amount;
            storm = fall;
        }
    }
    if (n.kind == Kind::Snow && blizzard && heavy) n.blizzard = blizzardAt(unixSeconds) * storm;
    return n;
}

float flurryFor(climate::Winter land, double unixSeconds) {
    switch (land) {
    case climate::Winter::Normal:
    case climate::Winter::Heavy: return kFlurry;
    case climate::Winter::Light:
        return kFlurry * burstAt(unixSeconds, kFlurryEvery, kFlurryRise, kFlurryHold, kFlurrySalt);
    default: return 0.0f;
    }
}

float overcast(bool wanted, Kind sky) { return wanted && sky == Kind::Rain ? 1.0f : 0.0f; }

bool gloomy(const std::string& map) { return map == "niflheim" || starts(map, "nif_fild"); }

float stormAt(double unixSeconds) { return burstAt(unixSeconds, kStormEvery, kStormRise, kStormHold, 0u); }

}  // namespace uagfx::weather
