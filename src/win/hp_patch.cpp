#include "win/hp_patch.hpp"

#include <iterator>

#include "core/hp_exe.hpp"
#include "win/code_detour.hpp"
#include "win/log.hpp"

namespace uagfx::win {

bool installHpShare() {
    static int done = -1;  // once: 1 in, 0 not
    if (done >= 0) return done == 1;
    size_t in = 0;
    for (const uint32_t at : hp_exe::kShares)
        in += codedetour::callInstead(at, hp_exe::kShareCode, sizeof hp_exe::kShareCode,
                                      reinterpret_cast<const void*>(&uagfx_hp_share));
    done = in == std::size(hp_exe::kShares);
    LOG_INFO("hp guard: %s (%zu of %zu places)",
             done ? "the HP told before its most no longer closes the game" : "this build of uaRO.exe has other code",
             in, std::size(hp_exe::kShares));
    return done == 1;
}

}  // namespace uagfx::win
