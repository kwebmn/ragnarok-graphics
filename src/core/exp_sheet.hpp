#pragma once
#include <array>
#include <vector>

#include "core/exp_back.hpp"
#include "core/exp_digits.hpp"
#include "core/live_picture.hpp"

namespace uagfx::expsheet {

// 3.0.29-beta.76: the one picture a kill's experience is drawn from by the card (uikit/triangles), instead of an
// element of the markup for each digit: every glyph in gold and in blue as large as its number stands, pixel for pixel
// (the job's alone stands as large as the character's), half as large again for the fall and half for the way to the
// bars; the stars when they are asked for. Made a glyph a frame, all of it there before a monster can die
class Sheet {
public:
    using Glyphs = std::array<spritefile::Image, expdigits::kGlyphs>;
    void give(Glyphs glyphs, spritefile::Image star);  // dot for dot, the crit's star (empty: none to be had)
    // The next glyph of it, for numbers `unit` of the target's pixels to one of the laws' (expdigits::unitOf); another
    // size than before: all of it anew. True: it is whole
    bool make(float unit, bool stars);
    bool whole() const { return whole_; }
    LivePicture& picture() { return picture_; }
    const LivePicture& picture() const { return picture_; }
    const expdigits::Dots& dots() const { return dots_; }

    void draw(uaui::Triangles& to, const expdigits::Number& n) const;  // its glyphs as they stand now
    std::array<expback::Star, 2> stars() const;  // the character's, the job's

private:
    struct Part {
        int glyph = 0;  // kGlyphs: a star
        bool job = false;
        float high = 0;  // the digits' it belongs to
        int x = 0, y = 0, w = 0, h = 0;
    };
    void lay();
    void paint(const Part& p);
    const Part* find(int glyph, bool job, float high) const;

    Glyphs glyphs_;
    spritefile::Image star_;
    expdigits::Dots dots_{};
    float unit_ = 0;
    bool stars_ = false, whole_ = false;
    std::vector<Part> parts_;
    size_t next_ = 0;
    spritefile::Image bright_;  // of the glyph painted last: its sizes one after another
    int brightGlyph_ = -1;
    LivePicture picture_;
};

// The crit's star (이팩트\msg.spr's fourth frame) in the numbers' colours: its five reds into five golds or blues
spritefile::Image starOf(const spritefile::Image& red, bool job);

}  // namespace uagfx::expsheet
