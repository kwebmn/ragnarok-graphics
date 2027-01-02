#pragma once
#include <cstdint>

namespace uagfx::map {

// 0.25: a map file's places (core/rsw.hpp) and the game's world (its camera, core/game_camera.hpp) share the middle of
// the map, ten units a tile and up along -y, but the axes along the ground may be turned around: x and z are each
// the file's or its opposite.
struct Point {
    float x = 0, y = 0, z = 0;
};

struct Axes {
    int8_t x = 0, y = 1, z = 0;  // the signs; x 0: not known
    bool known() const { return x != 0 && z != 0; }
};

// The game's own. Till 3.0.29-beta.90 they were found on each PC anew, from four torches the player had come by -
// until then nothing that needs the map's places was drawn there: no vault over Comodo's bay (seen on the virtual
// machine), no beds, no ceilings. In the logs of 765 players' reports they were these 1513 times, never others.
constexpr Axes kGameAxes{1, 1, 1};

inline Point toWorld(const Axes& a, const Point& p) { return Point{a.x * p.x, a.y * p.y, a.z * p.z}; }

}  // namespace uagfx::map
