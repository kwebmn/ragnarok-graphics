#include "core/light_mode.hpp"

#include <algorithm>

#include "core/config.hpp"
#include "core/effect_groups.hpp"

namespace uagfx::light {

bool Overrides::operator==(const Overrides& o) const {
    return superLight == o.superLight && battery == o.battery && other == o.other && effectsLevel == o.effectsLevel &&
           aiHidden == o.aiHidden && worldScaleMax == o.worldScaleMax && renderScaleMax == o.renderScaleMax &&
           fpsMax == o.fpsMax && minimisedFps == o.minimisedFps && noSharpen == o.noSharpen &&
           noAnisotropy == o.noAnisotropy && noSupersampling == o.noSupersampling && pacerSleeps == o.pacerSleeps &&
           noUpscaler == o.noUpscaler && noNearMaps == o.noNearMaps && flags == o.flags;
}

Overrides overridesOf(const Config& c, bool onBattery, Role role) {
    Overrides o;
    if (c.batterySaver && onBattery) {
        o.battery = true;
        o.effectsLevel = 1;
        o.worldScaleMax = 75;
        o.fpsMax = std::clamp(c.batteryFps, 15, 60);
        o.minimisedFps = 5;
        o.pacerSleeps = true;
        o.flags = kPlainUpscale;
    }
    if (c.superLight) {
        o.superLight = true;
        o.effectsLevel = 0;
        o.aiHidden = true;
        o.worldScaleMax = 50;
        o.renderScaleMax = 100;
        o.noSharpen = o.noAnisotropy = o.noSupersampling = true;
        o.noUpscaler = true;  // 3.0.28-beta.32
        o.noNearMaps = !c.nearMapsLight;
        o.flags = kFlatWorld | kWorld16 | kPointMips | kPlainUpscale;
    }
    if (c.windowOthersLight && role != Role::Main) {  // the stricter of each where another mode is on too
        o.other = true;
        o.effectsLevel = 0;
        o.aiHidden = true;
        o.renderScaleMax = std::min(o.renderScaleMax, 50);
        o.noSharpen = o.noSupersampling = o.noUpscaler = true;
        const int fps = role == Role::Hidden ? 2 : 5;
        o.fpsMax = o.fpsMax > 0 ? std::min(o.fpsMax, fps) : fps;
        o.minimisedFps = 2;
    }
    return o;
}

AiSettings aiAtStart(const Config& c) {
    AiSettings ai = c.ai;
    if (c.superLight) ai.enabled = ai.generate = false;
    return ai;
}

EffectSettings effectsOf(const EffectSettings& effective, const Overrides& o) {
    EffectSettings e = o.effectsLevel >= 3 ? effective : effect_groups::atMost(effective, o.effectsLevel);
    if (o.noNearMaps) e.nearMaps = false;
    return e;
}

int flatLevel(int width, int height, int levels, bool transparent) {
    if (levels <= 1 || width <= 0 || height <= 0) return 0;
    if (!transparent) return levels - 1;
    int level = 0;
    while (level + 1 < levels && std::min(width >> (level + 1), height >> (level + 1)) >= 16) ++level;
    return level;
}

int fpsLimit(int file, const Overrides& o) {
    if (o.fpsMax <= 0) return file;
    return file > 0 ? std::min(file, o.fpsMax) : o.fpsMax;
}

int savePowerFps(bool foreground, bool mapShown, bool driven) {
    return !foreground && !driven ? 15 : !mapShown ? 60 : 0;
}

int minimisedFps(bool savePower, bool driven, const Overrides& o) {
    if (o.battery || o.other) return o.minimisedFps;
    return savePower && !driven ? 10 : 0;
}

int minimisedWaitMs(int fps, bool loading) { return loading ? 0 : fps > 0 ? 1000 / fps : 15; }

bool drivenOverMcp(bool mcpEnabled, uint64_t lastCallMs, uint64_t nowMs) {
    return mcpEnabled && lastCallMs != 0 && nowMs >= lastCallMs && nowMs - lastCallMs < kDrivenMs;
}

}  // namespace uagfx::light
