#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/cave_shell.hpp"
#include "core/room_shell.hpp"
#include "core/rooms.hpp"
#include "core/rsm.hpp"
#include "core/rsw.hpp"

namespace uagfx::shells {

// 3.0.29-beta.63 (the owner 31.12: «там в помещениях и данжах не нравится потолок и стены которые дорисуются, надо
// сделать чтобы это нормально смотрелось как в обычном так и аниме режимах»): the 3D view's rooms and caves as one has
// them round oneself, where the makers - who looked at them from above - left blackness: a built room's walls and
// ceiling (core/room_shell), a natural cave's roof (core/cave_shell). Which of the two a room is its floor and its own
// walls tell, so one map may have both. They are the own ground's third mesh under a roof, as the land past the edges
// is under the sky: lit, darkened in its corners and drawn in the anime look as the ground itself is

// What a map gets. Nothing under the open sky and in Comodo's cave (its rift with the night sky is the shader's own,
// core/cave_look); the houses and the dungeons all there is; any other map under a roof - the guilds' castles, arenas,
// job tests - its built rooms alone: natural ground there may be a garden, a court
enum class Kind : uint8_t { None, Rooms, Whole };
Kind kindOf(const std::string& map);

struct Shells {
    roomshell::Plan rooms;
    caveshell::Plan cave;
    caveshell::Rock rock;  // the cave's picture, to be laid among the ground's own; side 0: none
    bool open = false;     // part of its floor has nothing of ours over it: a court, a hall of models, a cave without
                           // a rock to go by
    bool known() const { return rooms.known() || cave.known(); }
};
// `gat`: the map's walk map's file
Shells plan(const gnd::Ground& g, const std::string& map, const std::vector<uint8_t>& gat,
            const shellmesh::PictureOf& pictureOf);

// a model as it stands: where, how wide, how high, whether a cave's roof rests on it
shellmesh::Thing thingOf(const rsw::Model& at, const rsm::Model& file, bool posts);
// the heights of the ceilings and the roofs, by all that stands under them
void raise(Shells& s, float zoom, const std::vector<shellmesh::Thing>& things);

// The mesh by its parts, each of chunks of its own: the rooms' walls first, their ceilings from chunk `ceilings` on,
// the caves' roofs from chunk `roofs` on - and by its rooms, in the numbers of the map of them (Built::rooms)
struct Parts {
    enum class Has : uint8_t { Nothing, Shell, Roof };  // a court, a deck of models; walls and a ceiling; a cave's roof
    size_t ceilings = 0, roofs = 0, all = 0;
    bool closed = false;           // nothing of the map's floor is left open over
    std::vector<uint8_t> rooms;    // whose each chunk before `roofs` is
    std::vector<Has> has;          // what each room has over it
    Has of(int room) const { return room > 0 && size_t(room) < has.size() ? has[size_t(room)] : Has::Nothing; }
    // What is drawn while the player stands in `room` (0: not known, or all the rooms wanted - all of it): of a built
    // room's its own walls and ceiling - another's, seen from its inside, would stand before the camera that has come
    // into it backwards -, in a cave the roofs alone, in a court nothing. `ceiling`, `vault`: the switches
    bool shown(size_t chunk, int room, bool ceiling, bool vault) const;
    // nothing is left open over what is seen from there: the shader's own ceiling and vault are left out
    bool roofed(int room, bool ceiling, bool vault) const;
    // Whether the map's other rooms, of `count`, are left out of what is seen from there ([view3d] one_room): of a
    // built room they are - its walls are seen through from without -, of a cave not, its own rock is all there is
    // beside it; of a court, a deck of models: as before 3.0.29-beta.63, by the floors as core/rooms finds them
    enum class Alone : uint8_t { No, Yes, AsBefore };
    Alone alone(int room, int count) const {
        const Has has = of(room);
        return has == Has::Nothing ? Alone::AsBefore : has == Has::Shell && count > 1 ? Alone::Yes : Alone::No;
    }
};
struct Built {
    terrain::Mesh mesh;
    Parts parts;
    rooms::Map rooms;  // all the floors of the map, whatever they have over them; each cell the nearest one's
    size_t faces = 0;  // of its rooms
};
// `rock`: the cave's picture's number among the ground's
Built build(const gnd::Ground& g, const Shells& s, int rock, const shellmesh::Lights& lights);

}  // namespace uagfx::shells
