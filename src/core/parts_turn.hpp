#pragma once
#include <cstdint>

// 3.0.27-beta.79 (F189; 24 pictures in a row at Prontera's gate, 26.12): the driver's parts of the interface go into a
// picture of the game at its scene's end, but are laid out after it, at the present: each picture has the parts of the
// one before. Where the game went to another place between the two, those were the last place's: the loading picture
// stood 0.2 s under the old map's minimap, chat and «Please wait» (its own bar came a picture late: with nine of ten
// loading pictures no longer drawn, 3.0.27-beta.75, there often was no second one), the new map's first picture - a
// black one - had the bar and a key hint. No Windows here.
namespace uagfx::partsturn {

// Where the game is: its map starts so far (win/map_start), inside one now, a map's game mode (else the login's ones)
struct Where {
    unsigned starts = 0;
    bool starting = false;
    bool world = false;
};

// Which of the driver's parts a picture takes
enum class Parts : uint8_t {
    All,
    LoadingBar,  // the game's loading picture: as the game has it, its bar alone - laid out for this very picture
    Pointer,     // the first picture of another place: the parts laid out are the last one's
};

class Turn {
public:
    void laid(const Where& at) { laid_ = at; }  // the parts laid out for the next picture
    Parts of(const Where& at) const {  // the parts this picture takes
        if (at.starting) return Parts::LoadingBar;
        const bool here = !laid_.starting && laid_.starts == at.starts && laid_.world == at.world;
        return here ? Parts::All : Parts::Pointer;
    }

private:
    Where laid_;
};

}  // namespace uagfx::partsturn
