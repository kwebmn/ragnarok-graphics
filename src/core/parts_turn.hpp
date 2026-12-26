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

// 3.0.27-beta.80 (F191): which of uaUI's documents a frame of it has - the ones asked for since the last frame's end.
// The corners one sizes a part or a window by are asked for after it (where the parts stand is known by then): they
// are the next frame's, and stood over a map's loading picture - a frame of its own, made between the two. Such a
// frame begins anew: what was asked for before it is not in it.
class Asked {
public:
    unsigned now() const { return now_; }                       // what a document asked for now keeps
    bool here(unsigned asked) const { return asked == now_; }  // whether one asked for then is in this frame
    void end() { ++now_; }                                      // the frame's end
    void anew() { ++now_; }                                     // a frame of its own begins

private:
    unsigned now_ = 1;
};

}  // namespace uagfx::partsturn
