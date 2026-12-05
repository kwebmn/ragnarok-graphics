#include "core/process_exit.hpp"
#include "test.hpp"

namespace pe = uagfx::processexit;

TEST(process_exit_no_runtime_teardown_when_the_process_ends) {
    CHECK(!pe::runtimeTeardown(0, true));  // DLL_PROCESS_DETACH, the process ends (lpvReserved set)
    CHECK(pe::runtimeTeardown(0, false));  // FreeLibrary: as ever
    CHECK(pe::runtimeTeardown(1, false));  // DLL_PROCESS_ATTACH
    CHECK(pe::runtimeTeardown(1, true));   // a static load
    CHECK(pe::runtimeTeardown(3, true));   // DLL_THREAD_DETACH
}

TEST(process_exit_the_crash_handler_hands_on_to_the_game_s) {
    int ours = 0, game = 0, had = 0;
    CHECK(pe::handOnTo(&game, &ours, &had) == &game);      // the game's own put on top after the driver's
    CHECK(pe::handOnTo(&ours, &ours, &had) == &had);       // the driver's on top still: what it had
    CHECK(pe::handOnTo(nullptr, &ours, &had) == nullptr);  // none: Windows' own
}
