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
