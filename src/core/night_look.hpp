#pragma once
// 3.0.27-beta.52: the light of the time over the world drawn by day (shaders.cpp nightOf), as numbers - the night's
// pass (night_ps) lays it over what is drawn, the sky's pass over the land painted on the horizon (skyPanorama): one
// light on both sides of the drawn land's end. No Windows here.

#include "core/config_choices.hpp"
#include "core/region_look.hpp"
#include "core/seasons.hpp"

namespace uagfx::night_look {

struct Look {
    float tint[3] = {1.0f, 1.0f, 1.0f};  // the time of day's and the region's
    float saturation = 0.0f;             // the region's and the winter's, less one
    float cool[3] = {0.0f, 0.0f, 0.0f};  // the winter's cool tint, less one
    float winterLight = 0.0f;            // Lutie's winter light, 0-1
    float deep = 0.0f;                   // «Глибока ніч», 0-1 past the whole night
    float moon = 0.0f;                   // the moonlight's strength, 0-2
    float amount = 0.0f;                 // of the night, 0-1
};

// 3.0.29-beta.18 (the survey 30.12, 3: Prontera's sky as dark as a night's, the town under it as by day): how much of
// the night's light the world shows - ahead of the strength asked for (60 % shows 77 %), as the sky's stars and colours
// are; none and all as they were
float shownAmount(float night);

// By the effects' clock and switches, the region's look, the winter's (seasons::coolOf, winterLightOf); as made it
// changes nothing
Look of(const EffectSettings& effects, const region_look::Look& region, const seasons::Cool& cool, float winterLight);

}  // namespace uagfx::night_look
