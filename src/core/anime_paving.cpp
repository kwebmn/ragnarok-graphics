#include "core/anime_paving.hpp"

namespace uagfx::animepaving {

uint32_t kindOf(const std::string& map) {
    static const struct {
        const char* map;
        uint32_t kind;
    } kTowns[] = {{"izlude", kSetts},   {"rachel", kSetts},     {"geffen", kSetts},   {"brasilis", kSetts},
                  {"moscovia", kSetts}, {"yuno", kFlags},       {"lighthalzen", kFlags}, {"louyang", kFlags},
                  {"gonryun", kFlags},  {"aldebaran", kBricks}, {"morocc", kSandBricks},  {"moc_ruins", kSandBricks},
                  {"veins", kSandBricks},   {"alberta", kCobbles},  {"hugel", kCobbles}};
    for (const auto& t : kTowns)
        if (map == t.map) return t.kind;
    return kStones;
}

}  // namespace uagfx::animepaving
