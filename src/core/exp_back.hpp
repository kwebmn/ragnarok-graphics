#pragma once
#include <array>
#include <vector>

#include "core/config_choices.hpp"
#include "core/exp_digits.hpp"
#include "core/uaui_mesh.hpp"

namespace uagfx::expback {

// 3.0.29-beta.76 (the owner 2.01.2027: «цифры с опытом надо сделать побольше ... и както поярче, может с фоном какимто
// как у крита»; of the page's five: «сделай возможность выбора режимов отображения, с фоном, по умолчанию сделай сияния
// с лучами»): [interface] exp_gain_back - what stands behind a kill's numbers (core/exp_digits). It bursts as a number
// comes down into its place, goes where the number goes and is out before it: a star each, as the one behind a critical
// hit; one star behind both; a light with slowly turning rays each; a dark ribbon with gold edges; nothing.

// How it stands `s` seconds after its number came into sight: 0 not there; how large (1 its own size) and how bright
struct Burst {
    float size = 0, bright = 0;
};
Burst burst(ExpGainLook look, float s);

// A star's place in the picture (core/exp_sheet): the texture's coordinates; nothing of it: no stars to be had
struct Star {
    float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
};
// ... behind one kill's numbers as they stand now (the character's, the job's; a value of 0: not there), `dim` 0..1
// of its brightness: what needs no picture into `plain`, the stars into `pictured`
void behind(ExpGainBack back, ExpGainLook look, const std::array<expdigits::Number, 2>& now, float dim,
            const std::array<Star, 2>& stars, uaui::Triangles& plain, uaui::Triangles& pictured);

// One light: its middle, its reach across and down, how far its rays have turned (radians)
struct Light {
    float x = 0, y = 0, across = 0, down = 0, turn = 0, bright = 0;
    bool blue = false;
};
void light(uaui::Triangles& to, const Light& l);
void ribbon(uaui::Triangles& to, float x, float y, float w, float h, float line, float bright);

constexpr float kApart = 50;  // of the laws' pixels: about a light's reach
// Kills one upon another: how bright the one at `places[i]` stays while newer ones not `apart` from it are in sight
// (`since` the seconds each one is) - the newest whole, the older one's out soon after it came
struct Place {
    float x = 0, y = 0, since = 0;
};
float dimmed(const std::vector<Place>& places, size_t i, float apart);

}  // namespace uagfx::expback
