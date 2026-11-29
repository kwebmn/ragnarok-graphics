// 3.0.24-beta.63 (R-NV4XPK, R-JKZHES - the owner 29.11 on Payon's south bridge: «мосты не сходятся. и таких много
// мест»): the near ring's neighbours placed by the warps between the maps (the reference pack's routes) - edges
// touching, along the edge where the warp's cells meet - not by the world sheet's tiles alone (a tile's size is not
// its map's: Payon 57 px high = 393 cells for its 360, a 20-cell gap and pay_fild01 11 cells aside)
#include <cmath>
#include <string>
#include <vector>

#include "core/world_place.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

worldplace::Map mapOf(const std::string& name, int w, int h, float l, float t, float sw, float sh, float dx,
                      float dz) {
    worldplace::Map m;
    m.map = name;
    m.w = w, m.h = h;
    m.l = l, m.t = t, m.sw = sw, m.sh = sh;
    m.dx = dx, m.dz = dz;
    return m;
}

}  // namespace

TEST(world_links_from_the_pack) {
    const std::string pack = R"({"v":1,"routes":[["payon",122,27,"pay_fild01",333,356,"w","payonwarp003",null,0],)"
                             R"(["payon",223,117,"payon_in01",175,11,"w","payonwarp009",null,0],)"
                             R"(["payon_in01",180,43,"payon_in01",181,73,"w","x",null,0],)"
                             R"(["payon",181,104,"alberta",117,56,"k","Kafra",600,2]]})";
    const std::vector<worldplace::Link> links = worldplace::linksOf(pack);
    CHECK_EQ(links.size(), size_t(2));  // the warps between two maps alone (a Kafra's, one within a map out)
    CHECK(links[0].from == "payon" && links[0].x == 122 && links[0].y == 27);
    CHECK(links[0].to == "pay_fild01" && links[0].tx == 333 && links[0].ty == 356);
    CHECK(worldplace::linksOf("not json").empty());
}

TEST(world_place_by_a_warp) {
    // Payon 300 x 360 cells; pay_fild01 400 x 400 south of it on the sheet, its middle by the sheet's tiles 172 west
    // and 400 south; the warp at Payon's south edge (122, 27) lands at (333, 356) near pay_fild01's north edge
    worldplace::Map ours = mapOf("payon", 300, 360, 967, 746, 46, 57, 0, 0);
    std::vector<worldplace::Map> theirs = {mapOf("pay_fild01", 400, 400, 936, 804, 58, 57, -172.4f, -400.0f)};
    const std::vector<worldplace::Link> links = {{"payon", 122, 27, "pay_fild01", 333, 356}};
    worldplace::place(ours, theirs, links);
    CHECK(std::fabs(theirs[0].dx + 161.0f) < 1e-3f);  // (122 - 150) - (333 - 200): the bridges meet
    CHECK(std::fabs(theirs[0].dz + 380.0f) < 1e-3f);  // 180 + 200: the edges touch, no gap
    CHECK_EQ(theirs[0].via, 2);
    // the warp back alike (pay_fild01 (333, 360) to Payon (122, 31))
    std::vector<worldplace::Map> back = {mapOf("pay_fild01", 400, 400, 936, 804, 58, 57, -172.4f, -400.0f)};
    worldplace::place(ours, back, {{"pay_fild01", 333, 360, "payon", 122, 31}});
    CHECK(std::fabs(back[0].dx + 161.0f) < 1e-3f && std::fabs(back[0].dz + 380.0f) < 1e-3f);
}

TEST(world_place_touching_without_a_warp) {
    // a field east of ours on the sheet, no warp between them: its west edge at our east edge, its north-south place
    // the sheet's
    worldplace::Map ours = mapOf("a", 400, 400, 100, 100, 58, 57, 0, 0);
    std::vector<worldplace::Map> theirs = {mapOf("b", 360, 400, 159, 104, 53, 57, 410.0f, -27.0f)};
    worldplace::place(ours, theirs, {});
    CHECK(std::fabs(theirs[0].dx - 380.0f) < 1e-3f);
    CHECK(std::fabs(theirs[0].dz + 27.0f) < 1e-3f);
    CHECK_EQ(theirs[0].via, 1);
}

TEST(world_place_a_corner_by_the_ones_placed) {
    // ours; north of it a field placed by a warp 30 cells east; north-east a field with no warp: west edge on the
    // northern one's east edge, south edge on the eastern one's north edge
    worldplace::Map ours = mapOf("o", 400, 400, 100, 100, 58, 58, 0, 0);
    std::vector<worldplace::Map> theirs = {mapOf("n", 400, 400, 100, 42, 58, 58, 0.0f, 400.0f),
                                           mapOf("e", 400, 360, 158, 100, 58, 52, 400.0f, -20.0f),
                                           mapOf("ne", 400, 400, 158, 42, 58, 58, 400.0f, 400.0f)};
    const std::vector<worldplace::Link> links = {{"o", 230, 395, "n", 200, 6}};  // north edge to n's south edge
    worldplace::place(ours, theirs, links);
    CHECK(std::fabs(theirs[0].dx - 30.0f) < 1e-3f && std::fabs(theirs[0].dz - 400.0f) < 1e-3f);
    CHECK_EQ(theirs[0].via, 2);
    CHECK(std::fabs(theirs[1].dx - 400.0f) < 1e-3f);  // e touching ours
    CHECK(std::fabs(theirs[2].dx - 430.0f) < 1e-3f);  // ne beside n (placed 30 east)
    CHECK(std::fabs(theirs[2].dz - 360.0f) < 1e-3f);  // ne on e's north edge (e 360 high, 20 south: -20 + 180 + 200)
}

TEST(world_place_leaves_odd_warps) {
    worldplace::Map ours = mapOf("o", 400, 400, 100, 100, 58, 58, 0, 0);
    // a warp from the middle of the map (a house's door), and one whose place is far from the sheet's
    std::vector<worldplace::Map> theirs = {mapOf("s", 400, 400, 100, 158, 58, 58, 0.0f, -400.0f)};
    worldplace::place(ours, theirs, {{"o", 200, 200, "s", 200, 390}});
    CHECK_EQ(theirs[0].via, 1);  // touching by the sheet, the warp left out
    CHECK(std::fabs(theirs[0].dx) < 1e-3f && std::fabs(theirs[0].dz + 400.0f) < 1e-3f);
    std::vector<worldplace::Map> far = {mapOf("s", 400, 400, 100, 158, 58, 58, 0.0f, -400.0f)};
    worldplace::place(ours, far, {{"o", 395, 4, "s", 5, 396}});  // 390 cells aside of where the sheet has it
    CHECK_EQ(far[0].via, 1);
    CHECK(std::fabs(far[0].dx) < 1e-3f);
}

TEST(world_place_drops_a_map_over_ours) {
    // a guild's map a warp puts mostly over ours (Prontera's prt_gld by prt_fild01's warp): left out, not drawn twice
    worldplace::Map ours = mapOf("o", 312, 392, 812, 587, 58, 56, 0, 0);
    std::vector<worldplace::Map> theirs = {mapOf("n", 400, 400, 812, 529, 58, 58, 0.0f, 400.0f),
                                           mapOf("g", 320, 320, 830, 560, 32, 32, 7.0f, 221.0f)};
    const std::vector<worldplace::Link> links = {{"o", 156, 388, "n", 200, 10}, {"n", 200, 8, "g", 160, 300}};
    worldplace::place(ours, theirs, links);
    CHECK(theirs[0].keep && theirs[0].via == 2);
    CHECK(!theirs[1].keep);
}
