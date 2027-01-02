#pragma once
#include <string>
#include <vector>

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include "core/hud_tip.hpp"

namespace uagfx::uikit::paneltip {

// 3.0.29-beta.86: what a panel says of the thing pointed at (core/hud_tip) in RmlUi's markup - the ground and the words
// where the core has laid them, one markup for all the panels. Drawn only: it takes no pointer. A rem is its scale
struct LineV {
    Rml::String text, colour;
    float x = 0, y = 0, w = 0, h = 0, px = 13;
    bool bold = false;
};
struct Model {
    float w = 0, h = 0, s = 1;
    std::vector<LineV> lines;
};

const char* rml();
void bind(Rml::DataModelConstructor& c, Model& m);
// `colour`: a colour as the interface's theme has it, for the markup
Model modelOf(const hudtip::Tip& t, std::string (*colour)(uint32_t rgb));

}  // namespace uagfx::uikit::paneltip
