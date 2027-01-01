#include "win/gpu/room_seen.hpp"

#include <algorithm>
#include <vector>

#include "core/config.hpp"
#include "core/frame.hpp"
#include "win/gpu/map_world.hpp"

namespace uagfx::gpu {

SeenRoom roomSeen(const MapWorld& world, const OwnGround* shells, const EffectSettings& effects, const std::string& map,
                  const float viewToWorld[12], float targetZ) {
    const map::Axes axes = world.axes();
    if (!effects.oneRoom3d || !axes.known()) return {};
    if (shells) {
        using Alone = shells::Parts::Alone;
        const int room = rooms::roomSeen(shells->shellRooms, viewToWorld, targetZ, axes.x, axes.z);
        const Alone alone = shells->shellParts.alone(room, shells->shellRooms.count);
        if (alone != Alone::AsBefore) return alone == Alone::Yes ? SeenRoom{room, true} : SeenRoom{};
    }
    const rooms::Map* rooms = world.rooms();
    if (!rooms || rooms->count < 2 || !effects.ceiling3d || !cave_vault::ceilingFor(map, false)) return {};
    return {rooms::roomSeen(*rooms, viewToWorld, targetZ, axes.x, axes.z), false};
}

const rooms::Map* roomsOf(const MapWorld& world, const SeenRoom& room) {
    if (!room.ours) return world.rooms();
    const OwnGround* g = world.ownGround();
    return g ? &g->shellRooms : nullptr;
}

uint64_t roomsKey(const MapWorld& world, const SeenRoom& room) {
    const rooms::Map* rooms = roomsOf(world, room);
    const uint64_t laid = world.laidKey();
    if (!laid || !rooms || rooms->width <= 0 || rooms->height <= 0 ||
        rooms->widened.size() < size_t(rooms->width) * size_t(rooms->height))
        return 0;
    return laid * 2 + (room.ours ? 1 : 0);
}

bool inAnotherRoom(const MapWorld& world, const SeenRoom& room, const FrameRecord& rec, const DrawCmd& d,
                   const camera::Projection& p, const float viewToWorld[12]) {
    const rooms::Map* rooms = room.number > 0 ? roomsOf(world, room) : nullptr;
    if (!rooms) return false;
    const std::vector<uint8_t>& v = rec.vertexBytes();
    const size_t stride = FrameRecord::stride(d.fvf);
    const size_t looked = size_t(std::min<uint32_t>(d.vertexCount, 4)) * stride;
    if (!d.vertexCount || stride < 16 || d.vertexOffset + looked > v.size()) return false;
    const map::Axes axes = world.axes();
    const int its = rooms::roomOfDraw(*rooms, v.data() + d.vertexOffset, stride, d.vertexCount, viewToWorld, p.f0,
                                      p.f1, p.cx, p.cy, axes.x, axes.z);
    return its != 0 && its != room.number;
}

}  // namespace uagfx::gpu
