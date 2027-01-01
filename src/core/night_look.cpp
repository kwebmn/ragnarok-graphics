#include "core/night_look.hpp"

#include <algorithm>
#include <cmath>

#include "core/config.hpp"
#include "core/daylight.hpp"

namespace uagfx::night_look {

float shownAmount(float night) { return 1.0f - std::pow(1.0f - std::clamp(night, 0.0f, 1.0f), 1.6f); }

Look of(const EffectSettings& effects, const region_look::Look& region, const seasons::Cool& cool, float winterLight) {
    Look out;
    const daylight::Light day = daylight::at(effects.dayCycle ? effects.dayNow : -1);
    for (int k = 0; k < 3; ++k) {
        out.tint[k] = day.tint[k] * region.tint[k];
        out.cool[k] = cool.tint[k] - 1.0f;
    }
    out.saturation = region.saturation * cool.saturation - 1.0f;
    out.winterLight = winterLight;
    out.deep = float(std::clamp(effects.nightNow - 100, 0, 100)) / 100.0f;
    out.moon = effects.moonLight ? float(std::clamp(effects.moonStrength, 0, 200)) / 100.0f : 0.0f;
    out.amount = shownAmount(float(std::clamp(effects.nightNow, 0, 100)) / 100.0f);
    return out;
}

}  // namespace uagfx::night_look
