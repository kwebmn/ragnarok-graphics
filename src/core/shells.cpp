#include "core/shells.hpp"

#include <algorithm>

#include "core/cave_vault.hpp"
#include "core/near_ring.hpp"
#include "core/outdoors.hpp"
#include "core/text.hpp"

namespace uagfx::shells {

namespace {

constexpr size_t kBareMost = 32;  // cells with nothing over them that open no map: a step behind a door, an alcove

// courts no rule tells from a hall, by a cell of their ground (the census of 363 maps by the grass and the trees in
// their rooms, 1.01.2027: the one that is no winter garden)
struct Court {
    const char* map;
    int x, y;
};
constexpr Court kCourts[] = {{"payg_cas02", 24, 135}};  // a lawn with trees before a gate under tiled roofs

}  // namespace

Kind kindOf(const std::string& map) {
    const std::string m = text::lower(map);
    if (m.empty() || m == "comodo" || outdoors(m)) return Kind::None;
    if (cave_vault::forMap(m) || cave_vault::ceilingFor(m, false)) return Kind::Whole;
    // the caves by other names (looked at one by one, 1.01.2027): the abbey's hall over its chasm, Juperos, Kiel's
    // caves, Thor's volcano, the quests' and the job tests' caves
    for (const char* word : {"abbey", "juperos", "jupe_", "kh_kiehl", "thor", "que_god", "que_sign", "que_hugel",
                             "job_priest", "job_star", "job_sword", "job_thief", "priest_", "sword_"})
        if (m.find(word) != std::string::npos) return Kind::Whole;
    if (m == "cave") return Kind::Whole;
    // the towns' copies for duels, the racing tracks in the void, a churchyard
    if ((m.rfind("pvp_y_", 0) == 0 && m != "pvp_y_room") || m.rfind("turbo_", 0) == 0 || m == "alde_tt02" ||
        m == "gl_chyard")
        return Kind::None;
    return Kind::Rooms;
}

Shells plan(const gnd::Ground& g, const std::string& map, const std::vector<uint8_t>& gat,
            const shellmesh::PictureOf& pictureOf) {
    Shells s;
    const std::vector<uint8_t> walk = nearring::walkOf(gat, g.width, g.height);
    std::vector<uint8_t> decks;  // half a cell and more on models over the ground
    if (const std::vector<uint8_t> fine = nearring::decksOf(gat, g); !fine.empty()) {
        decks.assign(size_t(g.width) * size_t(g.height), 0);
        const size_t row = size_t(g.width) * 2;
        for (size_t y = 0; y < size_t(g.height); ++y)
            for (size_t x = 0; x < size_t(g.width); ++x) {
                const size_t a = y * 2 * row + x * 2;
                decks[y * size_t(g.width) + x] = fine[a] + fine[a + 1] + fine[a + row] + fine[a + row + 1] >= 2;
            }
    }
    const bool whole = kindOf(map) == Kind::Whole;
    const roomshell::Site site = !whole                                ? roomshell::Site::Grounds
                                 : cave_vault::ceilingFor(map, false) ? roomshell::Site::Houses
                                                                      : roomshell::Site::Dungeon;
    s.rooms = roomshell::plan(g, walk, decks, pictureOf, site);
    for (const Court& c : kCourts)
        if (text::lower(map) == c.map) {
            std::vector<uint8_t> courts(s.rooms.rooms.size(), 0);
            if (const int room = s.rooms.at(c.x, c.y)) courts[size_t(room)] = 1;
            roomshell::leaveOpen(s.rooms, courts);
        }
    if (s.rooms.caves.empty()) return s;
    if (whole) {
        s.cave = caveshell::plan(g, s.rooms.caves, pictureOf);
        s.rock = caveshell::rockOf(g, s.cave, pictureOf);
    }
    s.open = s.rock.side == 0;
    return s;
}

shellmesh::Thing thingOf(const rsw::Model& at, const rsm::Model& file, bool posts) {
    shellmesh::Thing t;
    const rsw::Placing placing(at);
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    for (const rsm::Face& f : file.faces)
        for (const auto& c : f.pos) {
            float p[3] = {c[0], c[1], c[2]};
            placing.put(p);
            for (int k = 0; k < 3; ++k) lo[k] = std::min(lo[k], p[k]), hi[k] = std::max(hi[k], p[k]);
        }
    if (lo[0] > hi[0]) return t;  // no faces: nothing there
    t.x = (lo[0] + hi[0]) / 2.0f, t.z = (lo[2] + hi[2]) / 2.0f;
    t.radius = std::max(hi[0] - lo[0], hi[2] - lo[2]) / 2.0f;
    t.top = -lo[1];
    // the guild war's castles from without: the folder 길드전 («guild war»), the word 건물 («building») - they stand in
    // each of the 20 old castles' courts and in no hall of theirs; the folder's railings and lanterns do
    t.outer = at.file.rfind("\xB1\xE6\xB5\xE5\xC0\xFC\\", 0) == 0 &&
              at.file.find("\xB0\xC7\xB9\xB0") != std::string::npos;
    if (cave_vault::Post post; posts && cave_vault::postOf(file, at, post))
        t.x = post.x, t.z = post.z, t.radius = post.radius, t.top = post.top, t.holds = true;
    return t;
}

void raise(Shells& s, float zoom, const std::vector<shellmesh::Thing>& things) {
    roomshell::rise(s.rooms, zoom, things);
    caveshell::raise(s.cave, zoom, things);
    s.open = s.open || s.rooms.bare > kBareMost;
}

bool Parts::shown(size_t chunk, int room, bool ceiling, bool vault) const {
    if (chunk >= roofs) return vault && (room == 0 || of(room) == Has::Roof);
    if (room != 0 && (chunk >= rooms.size() || int(rooms[chunk]) != room)) return false;
    return chunk < ceilings || ceiling;
}

bool Parts::roofed(int room, bool ceiling, bool vault) const {
    if (of(room) == Has::Shell) return ceiling;
    if (of(room) == Has::Roof) return vault && roofs < all;
    return room == 0 && closed && (ceiling || ceilings == roofs) && (vault || roofs == all);
}

Built build(const gnd::Ground& g, const Shells& s, int rock, const shellmesh::Lights& lights) {
    Built b;
    roomshell::Built rooms = roomshell::build(g, s.rooms, lights);
    const terrain::Mesh roofs = caveshell::build(g, s.cave, s.rock, rock, lights);
    b.mesh = std::move(rooms.walls);
    b.parts.ceilings = b.mesh.chunks.size();
    nearring::appendMesh(b.mesh, rooms.ceilings, {});
    b.parts.roofs = b.mesh.chunks.size();
    nearring::appendMesh(b.mesh, roofs, {});
    b.parts.all = b.mesh.chunks.size();
    for (const std::vector<uint16_t>* whose : {&rooms.wallsOf, &rooms.ceilingsOf})
        for (const uint16_t n : *whose) b.parts.rooms.push_back(rooms::numberOf(n));
    b.rooms = rooms::of(g.width, g.height, g.zoom, s.rooms.regions);
    b.parts.has.assign(size_t(rooms::kMost) + 1, Parts::Has::Nothing);
    if (!roofs.chunks.empty())
        for (size_t i = 0; i < s.rooms.caves.size(); ++i)
            if (s.rooms.caves[i]) b.parts.has[rooms::numberOf(s.rooms.regions[i])] = Parts::Has::Roof;
    for (size_t n = 1; n < s.rooms.rooms.size(); ++n)
        if (s.rooms.rooms[n].cells > 0) b.parts.has[rooms::numberOf(int(n))] = Parts::Has::Shell;
    b.parts.closed = !b.mesh.chunks.empty() && !s.open && (!s.cave.known() || !roofs.chunks.empty());
    b.faces = rooms.own + rooms.over + rooms.risers + rooms.panels + rooms.beams;
    return b;
}

}  // namespace uagfx::shells
