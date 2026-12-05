#include "core/process_exit.hpp"

namespace uagfx::processexit {

bool runtimeTeardown(unsigned long reason, bool processEnds) {
    return !(reason == 0 && processEnds);  // 0: DLL_PROCESS_DETACH
}

const void* handOnTo(const void* wasOnTop, const void* ours, const void* had) {
    return wasOnTop == ours ? had : wasOnTop;
}

}  // namespace uagfx::processexit
