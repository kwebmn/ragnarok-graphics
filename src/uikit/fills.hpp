#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace uagfx::uikit {

// 3.0.27-beta.57 (R-YEHSBF: the monsters' HP bars 4 ms of the game's thread a frame in a crowd): plain boxes that move
// every frame, drawn by ONE element of the markup instead of a row of a data-for each - <ua-fills data-attr-boxes="f"/>,
// a string of the model. A row is an element: thirteen expressions evaluated, a layout and a geometry of its own; here
// the string is read and one geometry made. Pixels as a <div> of the same place, size and background-color: the corners
// rounded to whole pixels (the document at a whole pixel), the colour with the element's opacity.
// 3.0.29-beta.62: a box may be shaded - `rgba` at its top, `foot` at its bottom
struct Fill {
    float x = 0, y = 0, w = 0, h = 0;  // the document's pixels
    uint32_t rgba = 0;                 // #rrggbbaa as the markup writes it
    uint32_t foot = 0;
    bool shaded = false;  // `foot` counts
};
struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    uint32_t rgba = 0, foot = 0;  // one colour: both the same
};

// Their string: whole pixels, so that it stays the same while nothing seen moved; what no pixel shows left out
std::string fillsText(const std::vector<Fill>& fills);
std::vector<Rect> fillsOf(std::string_view text);  // as far as it reads
void registerFills();                              // <ua-fills> known to the markup; once, after Rml::Initialise

}  // namespace uagfx::uikit
