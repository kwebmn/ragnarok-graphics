#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "core/shell_mesh.hpp"

namespace uagfx::roomshell {

// 3.0.29-beta.63: the walls and the ceiling of a built room. Its makers looked down into it and drew no ceiling, and no
// wall where one would have stood before the camera. Each such side gets a wall of the room's own plain pieces (its
// cornice under the ceiling, its plinth on the floor), a ceiling lies over the floor - planks with beams of the
// floor's own wood over planks, else plaster of the wall's calmest patch - and both are lit by the light the makers
// laid on the floor under them. (3.0.22-beta.23 had put the map's wall pictures on the makers' black blocks, .24 the
// map's commonest side picture on the open sides - in prt_castle the floor's tile.)

struct Wall {
    int texture = -1;
    float top = 0.0f, foot = 1.0f;           // the v of its upper edge and of its foot
    float tall = 30.0f;                      // the units between them
    std::vector<std::array<float, 2>> run;   // its plain pieces, a cell wide each, side by side: their u
    float neck = 0.0f, skirt = 1.0f;         // shares of its height: its cornice ends, its plinth begins
    bool even = false, joins = false;        // no post is drawn down it; its pieces' ends join
    float bright = 1.0f;                     // the makers' light on it against the floor's
};
struct Panel {
    int texture = -1;
    bool planks = false;
    float drawn = 0.0f;                       // how much is drawn on it (shellmesh::drawnOn); planks: 0
    int across = 1, down = 1;                 // the cells it repeats after
    std::vector<std::array<float, 8>> cells;  // across * down: u, v at a cell's corners (gnd::Surface's order)
    float beam[2][2][2] = {};                 // a beam's face: [its long edge][its end, a cell on] u, v
};
struct Room {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // its cells' box, x1 and y1 past it
    int cells = 0;
    float floor = 0.0f, high = 0.0f, top = 0.0f;  // up: its floor's middle height, its highest floor, its ceiling
    // what it is made of, as shares: of its walked cells the level ones and those on a model; of its edges the makers'
    // walls; of its cells bare rock that rises steeply; of the last cells one walks on those such rock begins beside
    float flat = 0.0f, decks = 0.0f, walled = 0.0f, steep = 0.0f, sloped = 0.0f;
    Wall wall;
    Panel panel;
};
struct Plan : shellmesh::Cells {
    std::vector<Room> rooms;     // from 1 on
    std::vector<uint16_t> regions;  // the floors as they were found, a cell's number: what `of` was before the caves
                                    // and the courts were struck out of it
    std::vector<uint8_t> caves;  // the walked cells of the rooms that are natural caves - none of this plan's; or empty
    size_t bare = 0;             // cells of ground one walks on with nothing over them: of a court, of a room no wall
                                 // is known of, of one that is a deck of models high over its ground
    bool known() const { return rooms.size() > 1; }
};

// What the map is: a dungeon, whose halls may be natural caves; houses, where a worn floor is a room's too; other
// grounds under a roof - castles, arenas - where a great floor without a wall of its makers' is a court
enum class Site : uint8_t { Dungeon, Houses, Grounds };

// A built room has a level floor or upright walls, a natural cave neither (the census of 182 maps: the caves 0-90 %
// level and 0-9 % walled, the houses 96 % and over). And a dungeon's hall the rock lies about in - a mine, a cellar
// broken through to a cave - is a cave with walls in it
bool natural(const Room& room, Site site);

// `walk`: nearring::walkOf, `decks`: the cells whose walk map runs over the ground, on models (a room that is one big
// deck gets no shell: its floor is none of the ground's)
Plan plan(const gnd::Ground& g, const std::vector<uint8_t>& walk, const std::vector<uint8_t>& decks,
          const shellmesh::PictureOf& pictureOf, Site site);
// the rooms told (by their numbers) are courts under the open sky: nothing of ours round them
void leaveOpen(Plan& p, const std::vector<uint8_t>& courts);
// the ceilings over the models that reach above the walls; a room a castle's building stands in is a court
void rise(Plan& p, float zoom, const std::vector<shellmesh::Thing>& things);

struct Built {
    terrain::Mesh walls, ceilings;                              // the ceilings with their beams
    std::vector<uint16_t> wallsOf, ceilingsOf;                  // whose each of their chunks is
    size_t own = 0, over = 0, risers = 0, panels = 0, beams = 0;  // their faces: over - above the makers' own walls
};
Built build(const gnd::Ground& g, const Plan& p, const shellmesh::Lights& lights);

}  // namespace uagfx::roomshell
