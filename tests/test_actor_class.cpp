#include "core/actor_class.hpp"
#include "test.hpp"

namespace ac = uagfx::actorclass;

TEST(actor_class_the_names_table_place_of_a_class) {
    CHECK(ac::place(0) == 0);
    CHECK(ac::place(3950) == 3950);
    CHECK(ac::place(3951) == 1);  // past 3950 the game's lookup takes 3950 off
    CHECK(ac::place(4001) == 51);
    CHECK(ac::place(-1) == -1);
}

TEST(actor_class_a_class_with_a_name_kept) {
    CHECK(ac::safe(0, 0, 100) == 0);
    CHECK(ac::safe(23, 4, 100) == 23);
    CHECK(ac::safe(4001, 0, 100) == 4001);
    CHECK(ac::safe(4049, 0, 100) == 4049);
}

TEST(actor_class_a_class_past_the_names_left_for_the_one_the_figure_had) {
    CHECK(ac::safe(6022, 3, 100) == 3);  // R-NX46YS: a mercenary's class for a player's figure
    CHECK(ac::safe(4050, 7, 100) == 7);
    CHECK(ac::safe(1002, 0, 100) == 0);  // a monster's
    CHECK(ac::safe(-1, 5, 100) == 5);
}

TEST(actor_class_neither_named_a_novice) {
    CHECK(ac::safe(6022, 6022, 100) == 0);
}

TEST(actor_class_no_names_read_nothing_changed) {
    CHECK(ac::safe(6022, 3, 0) == 6022);
}
