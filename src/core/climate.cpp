#include "core/climate.hpp"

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
    // December, January, February; a heavy winter's November and March too
    static const float kNormal[3] = {0.45f, 0.7f, 0.5f}, kLight[3] = {0.25f, 0.45f, 0.3f};
    static const float kHeavy[5] = {0.3f, 0.7f, 0.85f, 0.8f, 0.45f}, kRime[3] = {0.15f, 0.25f, 0.15f};
    const int winter = month == 12 ? 0 : month == 1 ? 1 : month == 2 ? 2 : -1;
    switch (w) {
    case Winter::Heavy:
        return month == 11 ? kHeavy[0] : month == 3 ? kHeavy[4] : winter >= 0 ? kHeavy[winter + 1] : 0.0f;
    case Winter::Normal: return winter >= 0 ? kNormal[winter] : 0.0f;
    case Winter::Light: return winter >= 0 ? kLight[winter] : 0.0f;
    case Winter::Rime: return winter >= 0 ? kRime[winter] : 0.0f;
    default: return 0.0f;
    }
}

bool rimeIn(Winter w, int month) {
    if (w == Winter::None) return false;
    if (month == 12 || month == 1 || month == 2) return true;
    return w == Winter::Heavy && (month == 11 || month == 3);
}

}  // namespace uagfx::climate
