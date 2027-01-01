#include "core/seasons.hpp"

#include <algorithm>

#include "core/climate.hpp"
#include "core/outdoors.hpp"
#include "core/weather.hpp"

namespace uagfx::seasons {

Look of(const std::string& map, int month, bool outdoors, const living::Place& place) {
    Look l;
    if (!outdoors || place.cave || place.underwater || place.sand) return l;
    if (place.snow) {  // snow all year: on the roofs and the tops too
        l.snow = 0.7f;
        return l;
    }
    // 3.0.25-beta.4 (the owner 9.12 «делай все» - the climate table): the snow by the land's winter - Rachel's deep
    // and longer, Payon's light, Niflheim's a frost on its dead ground (no autumn's grass, no spring's there)
    const climate::Winter winter = climate::of(map);
    if (winter == climate::Winter::Rime) {
        l.snow = climate::snowIn(winter, month);
        return l;
    }
    if (winter == climate::Winter::None || place.flowers == 3) return l;  // no seasons in the tropics
    l.snow = climate::snowIn(winter, month);
    l.wet = climate::thawIn(winter, month);  // 3.0.25-beta.5 (item 5): the thaw's puddles
    if (l.snow > 0.0f) l.dry = 0.3f;
    switch (month) {
    case 3: l.lush = l.snow > 0.0f ? 0.0f : 0.3f; break;
    case 4: l.lush = 0.6f; break;
    case 5: l.lush = 0.45f; break;
    case 9: l.dry = 0.15f; break;
    case 10: l.dry = 0.35f; break;
    case 11: l.dry = 0.5f; break;
    default: break;
    }
    return l;
}

living::Place withYear(living::Place place, const Look& year) {
    if (year.snow > 0.0f) {
        place.insects = false;
        place.flowers = -1;  // 2.7.6: and no flowers in the grass under the snow (R-NV24QA)
    }
    return place;
}

namespace {
float toward(float from, float to, float step) {
    return from < to ? std::min(to, from + step) : std::max(to, from - step);
}
}  // namespace

Look ease(const Look& shown, const Look& target, float seconds, float fadeSeconds) {
    if (!(fadeSeconds > 0.0f)) return target;
    const float step = std::max(seconds, 0.0f) / fadeSeconds;
    Look l;
    l.snow = toward(shown.snow, target.snow, step);
    l.dry = toward(shown.dry, target.dry, step);
    l.lush = toward(shown.lush, target.lush, step);
    l.wet = toward(shown.wet, target.wet, step);
    return l;
}

bool same(const Look& a, const Look& b) {
    return a.snow == b.snow && a.dry == b.dry && a.lush == b.lush && a.wet == b.wet;
}

Look withBrightAutumn(Look l, int month) {
    static const float kDrier[3] = {0.3f, 0.55f, 0.7f};
    if (l.dry <= 0.0f || l.snow > 0.0f || month < 9 || month > 11) return l;
    l.dry = std::max(l.dry, kDrier[month - 9]);
    return l;
}

float pictureSnow(const std::string& map, int month) {
    const bool open = outdoors(map);
    const living::Place place = living::placeOf(map, open, false);
    return place.snow ? 0.0f : of(map, month, open, place).snow;
}

float fallenAt(double unixSeconds) {
    const double length = double(2 * weather::kSnowRise + weather::kSnowHold);
    float most = 0.0f;
    for (int back = 0; back < 2; ++back) {  // this span's snowfall and the last one's, perhaps still melting
        const double into = unixSeconds - weather::snowfallStart(unixSeconds - back * double(weather::kSnowEvery));
        if (into <= 0.0) continue;
        const double f = into <= length ? into / length : 1.0 - (into - length) / kMeltSeconds;
        most = std::max(most, float(std::clamp(f, 0.0, 1.0)) * kFallen);
    }
    return most;
}

Look withFallen(Look l, float fallen) {
    if (l.snow > 0.0f) l.snow = std::min(1.0f, l.snow + std::max(fallen, 0.0f));
    return l;
}

Cool coolOf(float snowLying, float room) {
    static const float kCool[3] = {-0.045f, -0.02f, 0.03f};
    const float w = std::clamp(snowLying / 0.6f, 0.0f, 1.0f) * std::clamp(room, 0.0f, 1.0f);
    Cool c;
    for (int k = 0; k < 3; ++k) c.tint[k] = 1.0f + w * kCool[k];
    c.saturation = 1.0f - 0.08f * w;
    return c;
}

float winterLightOf(float snowLying, float room) {
    return std::clamp(snowLying / 0.6f, 0.0f, 1.0f) * std::clamp(room, 0.0f, 1.0f);
}

float winterRoomOf(const float tint[3]) {
    const float bluer = tint[2] / std::max(tint[0], 0.01f) - 1.0f;  // Geffen's 0.08, Lutie's 0.10, Prontera's -0.04
    return std::clamp(1.0f - bluer / 0.1f, 0.0f, 1.0f);
}

living::Place withTrees(living::Place place, trees::Season shown) {
    if (shown == trees::Season::Rime) place.leaves = -1;
    if (shown == trees::Season::Blossom) place.leaves = 2;
    return place;
}

uint32_t snowTone(int choice, bool anime) {
    if (choice <= kToneByLook || choice > kToneWhite) choice = anime ? kToneWarm : kToneSoft;
    if (choice == kToneWhite) return 0;
    return uint32_t(choice) + (anime ? kToneForAnime : 0u);
}

bool pollenIn(const Look& year, bool snowShown) { return !snowShown || year.snow <= 0.0f; }

int monthFor(int choice, int localMonth) {
    static const int kMonths[kSeasons] = {0, 4, 7, 10, 1};  // April, July, October, January
    return choice > kSeasonAuto && choice < kSeasons ? kMonths[choice] : localMonth;
}

}  // namespace uagfx::seasons
