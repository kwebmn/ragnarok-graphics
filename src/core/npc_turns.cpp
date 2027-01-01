#include "core/npc_turns.hpp"

namespace uagfx::npcturns {

Turn Turns::words(uint32_t npc, bool held, bool page) {
    Turn t;
    if (!npc_ || !held) return t;
    t.aside = true;  // its own number as well: one that waits says nothing, so this is another run of its script
    if (npc != npc_) t.as = npc_;
    if (!page) borrowed_ = true;
    return t;
}

void Turns::waits(Wait what, uint32_t npc) {
    forget();
    wait_ = what;
    npc_ = npc;
}

Turn Turns::ends(uint32_t npc, bool held, bool page) {
    Turn t;
    if (npc_ && npc != npc_ && !held) return t;  // lost() closes the one left behind
    if (npc_ && held && (npc != npc_ || wait_ != Wait::Close)) {
        t.hidden = !borrowed_;
        if (npc != npc_) t.closed = npc;
        return t;
    }
    if (page) {
        waits(Wait::Close, npc);
    } else {
        forget();
        t.closed = npc;  // the game shows nothing to close it with
    }
    return t;
}

void Turns::answered(uint32_t npc) {
    if (npc_ && npc == npc_) forget();
}

uint32_t Turns::lost(bool held, uint64_t nowMs) {
    if (!npc_ || held) {
        goneAt_ = 0;
        return 0;
    }
    if (!goneAt_) goneAt_ = nowMs;
    if (nowMs - goneAt_ < kGoneMs) return 0;
    const uint32_t npc = npc_;
    forget();
    return npc;
}

}  // namespace uagfx::npcturns
