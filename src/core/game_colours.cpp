#include "core/game_colours.hpp"

#include <algorithm>

#include "core/ai/picture_metrics.hpp"
#include "core/chat_panel.hpp"

namespace uagfx::gamecolour {
namespace {

constexpr uint32_t kBlack = 0x30;  // the brightest channel of what is black yet (the whispers' #222222)
constexpr double kReads = 4.5;     // WCAG's least contrast of a text: read as it is
constexpr double kEase = 5.5;      // what a colour is brought to that is not

}  // namespace

uint32_t onGround(uint32_t rgb, uint32_t ground, uint32_t plain) {
    if (std::max({rgb >> 16, rgb >> 8 & 0xFF, rgb & 0xFF}) < kBlack) return plain;
    if (chatpanel::contrastOn(rgb, ground) >= kReads) return rgb;
    const bool lighter = chatpanel::contrastOn(0xFFFFFF, ground) >= chatpanel::contrastOn(0x000000, ground);
    float lab[3];
    ai::oklabOf(rgb, lab);
    const auto at = [&](float lightness) {
        const float moved[3] = {lightness, lab[1], lab[2]};
        return ai::argbOfOklab(moved, 0);
    };
    // the least step of its lightness that is enough; past white and black a colour with a hue still goes on to them
    float little = lab[0], enough = lighter ? 1.2f : -0.2f;
    for (int i = 0; i < 12; ++i) {
        const float half = (little + enough) / 2;
        (chatpanel::contrastOn(at(half), ground) >= kEase ? enough : little) = half;
    }
    return at(enough);
}

}  // namespace uagfx::gamecolour
