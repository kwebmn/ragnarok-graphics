#pragma once
#include <map>
#include <string>

#include "core/char_info.hpp"
#include "core/sprite_file.hpp"
#include "core/window_panel.hpp"

namespace uagfx::win {

// 3.0.27-beta.77 (in place of 3.0.11-beta.273's snapshots): the characters' pictures on the characters' window. A
// snapshot was a part of the game's picture round the character, taken now and then while it played - and could not
// be right in the 3D view (there the character stands at the picture's foot with its back to the eye; the owner's logs
// of 26.12: an empty place twice), nor under the free camera, hidden (@hide) or minimised. Now the character itself,
// put together of the game's sprites (win/hero_picture) by the server's own record of it (core/char_info): as it is
// now, one never played on this computer too. Its plain head without `whole` ([interface] portraits off) or when the
// game has no such sprites.
class CharFigures {
public:
    void nextFrame() { left_ = 1; }  // a figure takes some files and pictures: one new one a frame
    // The picture for a place of the card `side` wide (at its middle); nullptr: none, or its turn has not come yet
    const panel::Picture* of(const charinfo::Info& who, int sex, int side, bool whole);
    int made() const { return made_; }  // grows with every new one: what shows them is to be drawn again
    void clear();                       // the window has gone

private:
    struct Figure {
        spritefile::Image whole;             // cut to what shows; empty: none could be made
        std::map<int, panel::Picture> fits;  // by the place's side
    };
    std::map<std::string, Figure> figures_;      // by its looks and the pack it was made of
    std::map<std::string, panel::Picture> heads_;  // by its looks and side
    int left_ = 0, made_ = 0, told_ = 0;
};

}  // namespace uagfx::win
