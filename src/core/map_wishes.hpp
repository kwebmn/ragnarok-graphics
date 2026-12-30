#pragma once
#include <cstdint>

// What of the settings a map's world is read for (win/gpu/map_world), and what a change among them asks of the map
// shown. 3.0.27-beta.77 (F185; the owner's PC 26.12: «Соседние карты рядом» off with «Своя земля» on - the neighbours
// stood there till another map was entered, since 3.0.24-beta.62, though the window says a change shows at once): one
// rule for all of them; before, MapWorld had a setter for each, and six of the twelve waited for the next map
namespace uagfx::mapwishes {

struct Settings {
    bool ownGround = false;  // 3.0.4-beta.10: [effects] own_ground, «Своя земля»
    // 3.0.20-beta.71: [view3d] room_walls - a house's black blocks beside its rooms in the rooms' wall pictures
    // (core/room_blocks), its open sides closed (core/pit_walls)
    bool roomWalls = true;
    bool walls = false;      // 3.0.23-beta.6: under a roof those walls wanted even with «Своя земля» off
    bool flatWalls = false;  // 3.0.23-beta.8: and their mesh alone, for Direct3D 11's 3D view
    // 3.0.22-beta.16 (the owner's R-D675ZA «склейка не очень», R-PTSZNW «горы в небе»): the hills and mountains of the
    // land past the edges - off under the horizon panorama: they hid its own mountains' feet, a second land before it
    bool outskirtsRelief = true;
    // 3.0.24-beta.61 (the owner 29.11: «Вариант 1: соседи в 3D вплотную»; core/near_ring): [view3d] near_maps - the
    // neighbours on the world sheet, their real ground, models and water past the map's edges. What follows is theirs:
    bool nearRing = false;
    bool easeSeams = true;  // 3.0.24-beta.79 (the owner: «стыки между картами ... некрасиво»): their borders eased
    bool realTowns = true;  // 3.0.24-beta.159 (R-SC9HX6 «два Геффена»): a field's painted copy of a town left out
    // 3.0.27-beta.8 (the owner 16.12 «а»: RO Classic+'s seam table): the maps placed so that a warp's landing lies on
    // the warp (worldplace::Rule::Landing); off: their edges touching (.63)
    bool seamsByPortals = true;
    // 3.0.24-beta.80 (the owner: «посмотри на нарисованную карту мира», ideas 6 and 2): the next maps' real ground past
    // them, the world map painting's open sea past a coast; 3.0.24-beta.155: the next maps in their own pictures
    bool farMaps = true, worldSea = true, farTextures = true;
    // 3.0.27-beta.96 (F223): [view3d] edge_land - outdoors with «Своя земля» and the neighbours off the plain land past
    // the edges by itself, over the makers' black there (the super-light mode's 3D view)
    bool landPast = false;
    // 3.0.27-beta.69: what the real shadows need of the ground and its models worked out with them (OwnGround's
    // sunMade) - no read is made again for it, the renderer works it out where it is not there
    bool sunShadows = false;
    // 3.0.29-beta.27 (the owner: «переноси»): the neighbours read in the game's own process too - Direct3D 11's 3D view
    // draws them there; how much of them its memory has room for the reading thread sees (own_ground::ringRoom)
    bool inGame = false;
    bool same(const Settings& o) const;  // but for sunShadows
};

// What the settings mean on a map: under the open sky (outdoors) the land past its edges - with its neighbours where
// they can be read at all (the 64-bit renderer; in the game's own process with Settings::inGame); under a roof
// its rooms' walls
struct Kind {
    bool outdoors = false;
    bool neighbours = false;
};

// What of the map's own ground is read: the whole of it, or («Своя земля» off) under a roof its walls alone
// (3.0.23-beta.6), outdoors the ring of the neighbours alone (3.0.24-beta.62), or the
// land past its edges alone (3.0.27-beta.96)
enum class Part : uint8_t { None, Whole, Walls, Ring };
Part partOf(const Settings& s, const Kind& map);

// One read for its ring or its land alone still wanted by the settings
inline bool keepsAlone(const Settings& s) { return s.nearRing || s.landPast; }

// A map's ground read for `was`: to be read again for `now`? (Not wanted any more - nothing is read, it is let go.)
bool groundAgain(const Settings& was, const Settings& now, const Kind& map);

}  // namespace uagfx::mapwishes
