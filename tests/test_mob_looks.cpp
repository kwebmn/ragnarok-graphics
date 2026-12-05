#include <string>

#include "core/mob_looks.hpp"
#include "test.hpp"

namespace ml = uagfx::moblooks;

namespace {
std::string names(int cls) {  // the table sends 2670 and 3406 as 1001
    if (cls == 1001) return "Scorpion";
    if (cls == 2670) return "Some Monster";
    if (cls == 3406) return "Another One";
    return "";
}
}  // namespace

// 3.0.24-beta.137 (the uAthena update's moblook): the look-alike's class back to the real monster by the server's name
TEST(mob_looks_real_monster_by_the_server_name) {
    CHECK(ml::isLook(1001));
    CHECK(!ml::isLook(0));
    CHECK(!ml::isLook(70000));
    CHECK(ml::realOf(1001, "Some Monster", names) == 2670);
    CHECK(ml::realOf(1001, "  another ONE ", names) == 3406);  // trimmed, any case
    CHECK(ml::realOf(1001, "Scorpion", names) == 1001);       // the look-alike itself
    CHECK(ml::realOf(1001, "", names) == 1001);               // no name told yet
    CHECK(ml::realOf(1001, "Nobody", names) == 1001);         // a name none of them has
    CHECK(ml::realOf(70000, "Some Monster", names) == 70000);  // not a look
}
