// 3.0.27-beta.48 (core/map_reads): what the maps' reading thread is asked for - a wish told in time isn't a reason to
// read the map again
#include <string>

#include "core/map_reads.hpp"
#include "test.hpp"

using namespace uagfx;
using mapreads::Look;

// the latest asked for alone is read, by its number
TEST(map_reads_the_latest_asked_for) {
    mapreads::Reads r;
    std::string name;
    uint32_t serial = 0;
    CHECK(!r.take(name, serial));
    CHECK_EQ(r.ask("prontera"), 1u);
    CHECK_EQ(r.ask("izlude"), 2u);
    CHECK(r.take(name, serial));
    CHECK(name == "izlude" && serial == 2u);
    CHECK(!r.take(name, serial));
    r.done();
    CHECK_EQ(r.ask("izlude"), 3u);  // asked for again: read again
    CHECK(r.take(name, serial));
    CHECK(name == "izlude" && serial == 3u);
}

// a town come to from a field (Rachel 22.12): the garlands' wish comes on with the first picture there, the town's
// read asked for just before it - or under way, not come to the eaves yet
TEST(map_reads_a_wish_told_in_time) {
    mapreads::Reads r;
    std::string name;
    uint32_t serial = 0;
    CHECK(!r.inTime("rachel", Look::Eaves));  // nothing asked for
    r.ask("rachel");
    CHECK(r.inTime("rachel", Look::Ground) && r.inTime("rachel", Look::Eaves));
    CHECK(!r.inTime("ra_fild03", Look::Eaves));  // another map's read
    CHECK(r.take(name, serial));
    CHECK(r.inTime("rachel", Look::Ground) && r.inTime("rachel", Look::Eaves));
    CHECK(!r.inTime("ra_fild03", Look::Eaves));
    r.look(Look::Ground);
    CHECK(!r.inTime("rachel", Look::Ground));  // too late for the own ground's, in time for those after it
    CHECK(r.inTime("rachel", Look::FlatWalls) && r.inTime("rachel", Look::Eaves));
    CHECK(r.inTime("rachel", Look::Snow));  // 3.0.27-beta.51: the snow's, while the neighbours' ground is made
    r.look(Look::Snow);
    CHECK(!r.inTime("rachel", Look::Snow) && r.inTime("rachel", Look::FlatWalls));
    r.look(Look::Eaves);
    CHECK(!r.inTime("rachel", Look::FlatWalls) && !r.inTime("rachel", Look::Eaves));
    r.done();
    CHECK(!r.inTime("rachel", Look::Ground) && !r.inTime("rachel", Look::Eaves));
}

// the next map asked for while one is read: the wishes are looked at anew for it
TEST(map_reads_the_next_map_looks_anew) {
    mapreads::Reads r;
    std::string name;
    uint32_t serial = 0;
    r.ask("ra_fild03");
    CHECK(r.take(name, serial));
    r.look(Look::Eaves);
    r.ask("rachel");
    CHECK(r.inTime("rachel", Look::Eaves));
    CHECK(!r.inTime("ra_fild03", Look::Eaves));
    r.done();
    CHECK(r.inTime("rachel", Look::Ground));
    CHECK(r.take(name, serial));
    CHECK(name == "rachel");
    CHECK(r.inTime("rachel", Look::Ground) && r.inTime("rachel", Look::Eaves));
    // the same map asked for again while it is read: that read has all of them
    r.look(Look::Eaves);
    r.ask("rachel");
    CHECK(r.inTime("rachel", Look::Ground));
}
