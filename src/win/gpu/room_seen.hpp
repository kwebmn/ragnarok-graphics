#pragma once
#include <cstdint>
#include <string>

#include "core/game_camera.hpp"
#include "core/rooms.hpp"

namespace uagfx {
class FrameRecord;
struct DrawCmd;
struct EffectSettings;
}  // namespace uagfx

namespace uagfx::gpu {

class MapWorld;
struct OwnGround;

// 3.0.20-beta.57 (R-J3GKD9 «тут другие комнаты видны», core/rooms): a house's map keeps its rooms side by side - the 3D
// view draws the one the player stands in alone, the others as if nothing were there ([view3d] one_room). For both
// renderers: which one it is, by what map of the rooms, and whether a draw of the game's stands in another
struct SeenRoom {
    int number = 0;  // 0: none - all of them drawn
    // 3.0.29-beta.63: by the walls and ceilings we give the map's rooms (core/shells), not by the houses' black alone
    bool ours = false;
};

// By the place the view looks at; `shells`: the own ground whose walls and ceilings are drawn in this view, null none.
// A room with walls of our own - on every map that has them: they are seen through from without, and behind them would
// stand the other rooms. One without - a court, a hall of models - as houses had it before
SeenRoom roomSeen(const MapWorld& world, const OwnGround* shells, const EffectSettings& effects, const std::string& map,
                  const float viewToWorld[12], float targetZ);
const rooms::Map* roomsOf(const MapWorld& world, const SeenRoom& room);
uint64_t roomsKey(const MapWorld& world, const SeenRoom& room);  // another with every other map of them; 0: none known

// 3.0.20-beta.59 (R-4Q8PHP «просматриваются порталы через стены»): whether a blended draw of the game's stands in
// another room than `room` - a portal's rings and sparks, an effect, a sprite there: left out (they lay lit over the
// dark, with no depth of their own for the haze's pass to tell them by)
bool inAnotherRoom(const MapWorld& world, const SeenRoom& room, const FrameRecord& rec, const DrawCmd& d,
                   const camera::Projection& p, const float viewToWorld[12]);

}  // namespace uagfx::gpu
