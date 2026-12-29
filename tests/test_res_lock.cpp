#include "core/res_lock.hpp"
#include "core/res_tree_exe.hpp"
#include "test.hpp"

namespace rl = uagfx::reslock;

TEST(res_lock_taken_while_a_map_s_model_loader_is_there) {
    CHECK(rl::take(false, true, false) == rl::Take::No);  // no loader: the game's thread alone in the cache
    CHECK(rl::take(true, false, false) == rl::Take::No);  // the manager (and its lock) not made
    CHECK(rl::take(true, true, false) == rl::Take::Wait);
}

TEST(res_lock_never_waited_for_inside_a_directdraw_call) {
    CHECK(rl::take(true, true, true) == rl::Take::Try);  // R-STGQE9: the loader may wait for the driver's lock
}

TEST(res_lock_the_log_tells_the_first_waits_then_each_hundredth) {
    CHECK(!rl::tell(0));
    CHECK(rl::tell(1));
    CHECK(rl::tell(5));
    CHECK(!rl::tell(6));
    CHECK(!rl::tell(99));
    CHECK(rl::tell(100));
    CHECK(!rl::tell(150));
    CHECK(rl::tell(200));
}

TEST(res_lock_the_game_s_five_functions_each_starts_with_a_whole_jump_s_room) {
    size_t n = 0;
    const rl::Fn* fns = rl::functions(n);
    CHECK(n == 5);
    for (size_t i = 0; i < n; ++i) {
        CHECK(fns[i].size >= 5);
        CHECK(fns[i].args <= 1);
        for (size_t j = 0; j < i; ++j) CHECK(fns[j].at != fns[i].at);
    }
}

TEST(res_lock_the_unload_s_copied_start_ends_before_the_tree_patches_in_it) {
    size_t n = 0;
    const rl::Fn* fns = rl::functions(n);
    bool unload = false;
    for (size_t i = 0; i < n; ++i) {
        if (fns[i].at != 0x513770) continue;
        unload = true;
        CHECK(fns[i].at + fns[i].size <= uagfx::res_tree_exe::kCalls[0]);
        CHECK(fns[i].at + fns[i].size <= uagfx::res_tree_exe::kUnloadMissing);
    }
    CHECK(unload);
}

// 3.0.24-beta.152 (the owner's .151 log: the five lines went to prontera's «a file's check» at 0.00 ms, malangdo's
// waits not told): the waits counted for each load of a map's models and for each of the five functions apart
TEST(res_lock_the_waits_counted_per_load_and_function) {
    rl::Tally t;
    CHECK(!rl::seen(t, 0));                  // no loader yet: nothing to start
    CHECK_EQ(rl::count(t, 0x100, 1), 1u);   // a load: its first wait of «a file's check»
    CHECK_EQ(rl::count(t, 0x100, 1), 2u);
    CHECK_EQ(rl::count(t, 0x100, 0), 1u);   // another function: its own count
    CHECK(!rl::seen(t, 0x100));              // the same load
    CHECK(rl::seen(t, 0x104));               // another loader: a new load
    CHECK_EQ(rl::count(t, 0x104, 1), 1u);
    CHECK(rl::seen(t, 0));                   // no loader between two maps
    CHECK_EQ(rl::count(t, 0x104, 1), 1u);   // the same handle for the next map: a new load all the same
    CHECK_EQ(rl::count(t, 0x104, 5), 0u);   // past the five: none
}

// 3.0.28-beta.41 (a town's first picture: 45 waits for the loader in one frame)
TEST(res_lock_gate_holds_the_loader_from_a_wait_to_the_frame_s_end) {
    rl::Gate g;
    CHECK_EQ(g.left(5.0), 0.0);
    CHECK(!g.frameEnd(5.0));
    CHECK(!g.asked(0, 10.0));  // no loader
    CHECK(g.asked(7, 10.0));
    CHECK_EQ(g.left(30.0), 80.0);
    CHECK(g.asked(7, 40.0));  // again in the same frame: not longer for it
    CHECK_EQ(g.left(40.0), 70.0);
    CHECK(g.frameEnd(60.0));
    CHECK_EQ(g.left(60.0), 0.0);
    CHECK_EQ(g.heldMs(), 50.0);
}

TEST(res_lock_gate_never_holds_the_loader_for_long) {
    rl::Gate g;
    CHECK(g.asked(7, 0.0));
    CHECK_EQ(g.left(100.0), 0.0);  // no frame's end came: it goes on by itself
    CHECK(g.asked(7, 150.0));      // a hold of its own
    CHECK_EQ(g.heldMs(), 100.0);
    CHECK(g.frameEnd(250.0));
    CHECK(g.asked(7, 300.0));
    CHECK_EQ(g.left(300.0), 50.0);  // what is left of a load's 250
    CHECK(g.frameEnd(400.0));
    CHECK_EQ(g.heldMs(), 250.0);
    CHECK(!g.asked(7, 410.0));
    CHECK_EQ(g.left(410.0), 0.0);
    CHECK(g.asked(8, 420.0));  // another map's loader
    CHECK_EQ(g.left(420.0), 100.0);
    CHECK(g.frameEnd(520.0));
    g.gone();  // between two maps: the same handle again is a new load
    CHECK_EQ(g.heldMs(), 0.0);
    CHECK(g.asked(8, 600.0));
    CHECK_EQ(g.left(600.0), 100.0);
}

TEST(res_lock_the_getter_s_copied_start_has_a_jump_s_room) {
    CHECK_EQ(rl::getter().at, 0x5131F0u);
    CHECK_EQ(int(rl::getter().size), 9);
}
