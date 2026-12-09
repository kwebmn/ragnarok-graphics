#include "core/climate.hpp"

#include <algorithm>

#include "core/trees.hpp"

namespace uagfx::climate {

namespace {
bool startsWithAny(const std::string& map, const char* const* prefixes, int n) {
    for (int i = 0; i < n; ++i)
        if (map.compare(0, std::char_traits<char>::length(prefixes[i]), prefixes[i]) == 0) return true;
    return false;
}
}  // namespace

Winter of(const std::string& map) {
    static const char* const kHeavy[] = {"ra_", "rachel", "mosk", "moscovia", "ice_dun", "xmas"};
    static const char* const kLight[] = {"pay", "alb", "alberta", "ama", "lou", "gon"};
    static const char* const kRime[] = {"nif", "gl_", "glast"};
    static const char* const kNone[] = {"jaw", "beach_dun", "ma_"};  // Jawaii, the beach, Malaya (+ the evergreen)
    if (startsWithAny(map, kRime, 3)) return Winter::Rime;
    if (startsWithAny(map, kNone, 3) || trees::evergreen(map)) return Winter::None;
    if (startsWithAny(map, kHeavy, 6)) return Winter::Heavy;
    if (startsWithAny(map, kLight, 6)) return Winter::Light;
    return Winter::Normal;
}

float snowIn(Winter w, int month) {
    // December, January, February; 3.0.25-beta.5 (item 5): February the deepest, March's thaw a little left (a heavy
    // winter's from November to April)
    // 3.0.25-beta.15 (the owner 10.12, the winter page's 10: «добавить»): a light winter's January nearly whole,
    // its December and February more than patches (were 0.25, 0.45, 0.3); still none in March - it melts first
    static const float kNormal[4] = {0.45f, 0.7f, 0.8f, 0.2f}, kLight[3] = {0.35f, 0.62f, 0.45f};
    static const float kHeavy[6] = {0.3f, 0.7f, 0.85f, 0.9f, 0.7f, 0.25f}, kRime[3] = {0.15f, 0.25f, 0.15f};
    const int winter = month == 12 ? 0 : month >= 1 && month <= 3 ? month : -1;  // December 0 ... March 3
    switch (w) {
    case Winter::Heavy:
        return month == 11 ? kHeavy[0] : month == 4 ? kHeavy[5] : winter >= 0 ? kHeavy[winter + 1] : 0.0f;
    case Winter::Normal: return winter >= 0 ? kNormal[winter] : 0.0f;
    case Winter::Light: return winter >= 0 && winter < 3 ? kLight[winter] : 0.0f;
    case Winter::Rime: return winter >= 0 && winter < 3 ? kRime[winter] : 0.0f;
    default: return 0.0f;
    }
}

bool rimeIn(Winter w, int month) {
    if (w == Winter::None) return false;
    if (month == 12 || month == 1 || month == 2) return true;
    return w == Winter::Heavy && (month == 11 || month == 3);
}

bool bloomIn(Winter w, int month) {
    switch (w) {
    case Winter::Light: return month == 3 || month == 4;
    case Winter::Normal: return month == 4 || month == 5;
    case Winter::Heavy: return month == 5;
    default: return false;  // the tropics', the desert's, Niflheim's dead woods
    }
}

float thawIn(Winter w, int month) {
    switch (w) {
    case Winter::Normal: return month == 3 ? 0.6f : 0.0f;
    case Winter::Light: return month == 3 ? 0.4f : 0.0f;
    case Winter::Heavy: return month == 4 ? 0.6f : 0.0f;
    default: return 0.0f;  // no snow to melt: a frost's, the tropics'
    }
}

float shortDayIn(Winter w, int month) {
    if (w == Winter::None) return 0.0f;
    return month == 12 || month == 1 ? 1.0f : month == 11 || month == 2 ? 0.5f : 0.0f;
}

float iceIn(Winter w, float snowLying) {
    if (w != Winter::Normal && w != Winter::Heavy) return 0.0f;
    const float t = std::clamp((snowLying - 0.4f) / 0.2f, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

}  // namespace uagfx::climate
