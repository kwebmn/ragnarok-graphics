#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

#include "core/camera_solids.hpp"

namespace uagfx::win::modelcensus {

// 3.0.20-beta.1 (stage 1 of «Модели нашим рендером»): the game's model node draw (core/model_census kNodeDraw) hooked -
// its time, nodes and faces a frame, and a few nodes a frame checked: their drawn vertices' colours against the colours
// in the game's memory; nothing drawn differently
void install();
// at the game's present: the frame's tally (the time since the last one), the log line every 30 s
void frame();
// the game's vertex pool grown at `at` by `n` vertices (win/exe_hot growHook) - the first in a node's own draw is its
// faces' block
void noteGrow(uint32_t vector, uint32_t at, uint32_t n);
// 3.0.20-beta.3 (stage 2a): the node being drawn had its vertices projected (win/exe_hot modelProjection) - its
// node-local points and the game's node-to-view matrix: a static node not yet sent on this map is captured whole
// (core/game_models) and sent to the renderer, a few a frame
void noteProjection(const float* points, const float* matrix, int count);
// a new map: the nodes captured so far let go (the renderer lets them go at the new map's first)
void mapChanged();
// 3.0.20-beta.4 (stage 2b): [view3d] own_models, each frame; before the frame's record goes to the renderer: the nodes
// left out of the game's draw so far this frame told (Msg::GameModelsFrame) when more came
void setOn(bool on);
void beforeRecord();
// 3.0.20-beta.22 (R-8UPTJW's gate, R-7VAPER's warehouse - their walls missing): the console's «Записати моделі
// навколо» - the next whole frame's nodes the game draws itself near the player written into the log (where they
// stand in the world, their faces, mirrored or not), ours counted, the renderer asked for its side with that frame
void dumpAround();
// 3.0.20-beta.70 (the owner's pick 1 of the camera's options; core/camera_solids): the still nodes captured on this
// map as triangles in the world - for the 3D view's camera, in place of their models' boxes; the game's thread's
const solids::Set& solidsNow();
// 3.0.24-beta.159 (R-SC9HX6 «два Геффена»; the renderer's Renderer::LeftOutSink): the map's models that are a field's
// painted copy of the town beside it in the 3D view's near ring - `count` places of 9 floats, each its .rsw's pos, rot,
// scale as the game's actor holds them from +0. While the 3D view is on their actors' nodes are not drawn and none of
// their triangles is the camera's wall; none (or another map's) - drawn again. Any thread: taken at the next frame.
void leftOutCame(const std::string& map, const float* places, size_t count);
// whether the actor of this root node (+0x28) is so hidden now (view3d's boxes leave it out)
bool leftOut(uint32_t root);
// 3.0.25-beta.29 (R-3GTWBA, malangdo: the ship's deck things hung in the air - its node left to the renderer, which had
// none of it; the renderer's Renderer::UnknownModelsSink): those nodes given back to the game - drawn by it again from
// the next frame, each captured once more a map (a second time not: the game keeps it). Any thread: taken at the next
// frame.
void unknownCame(const uint32_t* ids, size_t count);

}  // namespace uagfx::win::modelcensus
