#include "win/gpu/map_reading.hpp"

#include <algorithm>

#include "core/cave_vault.hpp"
#include "win/log.hpp"
#include "win/qpc.hpp"

// Under a roof what the 3D view has round the map's rooms and caves (3.0.29-beta.63; core/shells): their walls, their
// ceilings and their roofs, in the own ground's third mesh - where outdoors the land past the edges is
namespace uagfx::gpu {

// 3.0.22-beta.47 (the owner: «да, для всех»): every map under a roof, but for the few whose look is another
// (shells::kindOf). Their faces carry their whole light, so a white lightmap goes after the ground's own - before the
// atlas and whatever else is made of those
void MapWorld::OwnMaking::askShells() {
    shell.wanted = set.roomWalls && shells::kindOf(name) != shells::Kind::None;
    if (shell.wanted && !own->wallsOnly) shell.white = shellmesh::addWhite(full);
}

// which of its cells are rooms and which caves, and what they are made of: on a thread of its own meanwhile, by the
// ground's pictures as they are read (the next ones only go after them)
void MapWorld::OwnMaking::planShells() {
    if (!shell.wanted) return;
    for (const OwnGround::Picture& p : own->textures)
        shell.pictures.push_back(p.levels.empty() ? shellmesh::Pixels{}
                                                  : shellmesh::Pixels{p.width, p.height, p.levels[0].data()});
    shellBranch.begin([this] {
        const LONGLONG from = qpc::ticks();
        std::vector<uint8_t> gat;
        if (!reading.readGame("data\\" + name + ".gat", gat)) gat.clear();  // all of its ground walked on then
        shell.plan = shells::plan(full, name, gat, [this](int which, shellmesh::Pixels& out) {
            if (which < 0 || size_t(which) >= shell.pictures.size()) return false;
            out = shell.pictures[size_t(which)];
            return out.argb != nullptr;
        });
        shell.planMs = qpc::msSince(from);
    });
}

void MapWorld::OwnMaking::buildShells() {
    shellBranch.join();
    shells::Shells& plan = shell.plan;
    if (plan.known()) {
        const LONGLONG from = qpc::ticks();
        std::vector<shellmesh::Thing> things;  // all that stands under them
        const bool posts = cave_vault::postsFor(name);
        for (size_t i = 0; i < w.models.size() && i < perInstance.size(); ++i)
            if (perInstance[i]) things.push_back(shells::thingOf(w.models[i], *perInstance[i], posts));
        shells::raise(plan, full.zoom, things);
        reading.goOn();
        // a cave's rock: a picture of its own after the ground's, drawn again and again by its name (Picture::of)
        const int rock = int(own->textures.size());
        const int side = plan.rock.side;
        if (side > 0) {
            OwnGround::Picture quilt, named;
            quilt.width = quilt.height = side;
            quilt.levels.push_back(std::move(plan.rock.argb));
            addLevels(quilt);
            named.of = rock;
            own->textures.push_back(std::move(quilt));
            own->textures.push_back(std::move(named));
        }
        shells::Built built =
            shells::build(full, plan, rock + 1, shellmesh::Lights{own->atlas, shell.white, sun, corners.land});
        own->outskirts = std::move(built.mesh);
        own->shell = !own->outskirts.chunks.empty();
        own->shellParts = std::move(built.parts);
        own->shellRooms = std::move(built.rooms);
        const size_t rooms = size_t(std::count_if(plan.rooms.rooms.begin(), plan.rooms.rooms.end(),
                                                  [](const roomshell::Room& r) { return r.cells > 0; }));
        LOG_INFO("own ground: %s - for the 3D view walls and ceilings round %zu of its rooms (%zu faces), %s; %u "
                 "vertices in %u chunks; %s; planned in %.0f ms beside the rest, made in %.0f ([view3d] room_walls)",
                 name.c_str(), rooms, built.faces,
                 side > 0 ? "a roof of its slopes' rock over its caves" : "no cave to be roofed",
                 unsigned(own->outskirts.vertices.size()), unsigned(own->outskirts.chunks.size()),
                 own->shellParts.closed ? "closed all over" : "part of it open: the plain ceiling there", shell.planMs,
                 qpc::msSince(from));
    } else if (shell.wanted) {
        LOG_INFO("own ground: %s - no room of its ground to give walls and a ceiling (planned in %.0f ms)",
                 name.c_str(), shell.planMs);
    }
    own->cornersGame = std::move(corners.game);
    own->cornersLand = std::move(corners.land);
}

// «Своя земля» off (3.0.23-beta.6; always so on Direct3D 11): the game's own ground, models and water stay - of ours
// the shells alone, with the pictures they wear and no lightmap but the white one
void MapWorld::OwnMaking::makeShellsAlone() {
    gnd::Ground lit;
    shell.white = shellmesh::addWhite(lit);
    own->atlas = terrain::lightmapAtlas(lit);
    lightCorners();
    buildShells();
    std::vector<uint8_t> worn(own->textures.size(), 0);
    for (const terrain::Batch& b : own->outskirts.batches) {
        if (b.texture < 0 || size_t(b.texture) >= worn.size()) continue;
        const int of = own->textures[size_t(b.texture)].of;
        worn[of >= 0 && size_t(of) < worn.size() ? size_t(of) : size_t(b.texture)] = 1;
    }
    for (size_t t = 0; t < worn.size(); ++t)
        if (!worn[t]) std::vector<std::vector<uint32_t>>().swap(own->textures[t].levels);
    fitMemory();
}

}  // namespace uagfx::gpu
