#pragma once
#include <array>
#include <string>
#include <vector>

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include "core/exp_strip.hpp"

namespace uagfx::uikit::expbar {

// 3.0.18-beta.23 (the plan 2026-11-09-uaui-migration, stage 4 - by hand): the experience's strip in RmlUi's markup;
// 3.0.29-beta.78 in the three looks of [interface] exp_bars_look (core/exp_strip): a dark band along the screen's foot,
// the base's bar and the job's with a tick each 10 %, the flash where a number came in, the words in them - or, over
// the thin lines, the last gain's label. Drawn only: its part keeps the pointer. A dp of its own is the strip's scale
struct WordV {
    Rml::String text;
    float x = 0;
};
struct BarV {
    bool on = false, last = false;
    float x = 0, y = 0, w = 0, h = 0;
    float f = 0;             // its lit share, per cent
    float lit = 0, gop = 1;  // the flash's and the gain's opacities: theirs alone change each frame
    WordV level, pct, gain, numbers, left;
};
struct Model {
    float w = 0, h = 0, sh = 0;  // the document as wide as the screen; the strip at its foot
    bool words = false;
    BarV base, job;
    Rml::String gain;  // the thin lines' label
    bool gainOn = false;
    float gainOp = 0;
    std::vector<float> ticks{10, 20, 30, 40, 50, 60, 70, 80, 90};
};

const char* rml();
void bind(Rml::DataModelConstructor& c, Model& m);
// What of it shows: the strip, both experiences in words (the base's, the job's), how much of the last gain still shows
// (0..1), its label for the thin lines, the flashes where the numbers came in
struct Shown {
    expstrip::Strip strip;
    std::array<charblock::ExpWords, 2> words;
    std::string label;
    float gain = 0;
    std::array<float, 2> lit{};
};
Model modelOf(const Shown& s, int targetWidth, const expstrip::Measure& width);

}  // namespace uagfx::uikit::expbar
