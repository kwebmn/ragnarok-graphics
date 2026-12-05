#include "core/actor_class.hpp"

namespace uagfx::actorclass {

long long place(int cls) {
    if (cls < 0) return -1;
    return cls > 3950 ? cls - 3950 : cls;  // uaRO.exe FUN_0062e680: cmp eax, 0xF6E; jle; [first + eax*4 - 0x3DB8]
}

int safe(int cls, int now, size_t names) {
    if (names == 0) return cls;
    const auto named = [names](int c) {
        const long long at = place(c);
        return at >= 0 && static_cast<unsigned long long>(at) < names;
    };
    if (named(cls)) return cls;
    return named(now) ? now : 0;
}

}  // namespace uagfx::actorclass
