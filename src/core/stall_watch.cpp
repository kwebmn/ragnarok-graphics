#include "core/stall_watch.hpp"

namespace uagfx::stallwatch {

Event Watch::look(uint32_t beats, uint64_t nowMs) {
    if (!seen_ || beats != beats_) {
        const bool ended = still_;
        if (ended) stillMs_ = nowMs - changedMs_;
        seen_ = true;
        still_ = false;
        hangTold_ = false;
        beats_ = beats;
        changedMs_ = nowMs;
        return ended ? Event::Ended : Event::None;
    }
    if (still_ || nowMs - changedMs_ < kStillMs) return Event::None;
    still_ = true;
    return Event::Began;
}

bool Watch::hangDue(uint64_t nowMs) {
    if (!still_ || hangTold_ || nowMs - changedMs_ < kHangMs) return false;
    hangTold_ = true;
    return true;
}

Event SlowFrame::look(uint32_t beats, uint64_t nowMs, bool busy) {
    const bool moved = !seen_ || beats != beats_;
    const bool was = slow_;
    if (moved || busy) {
        lastMs_ = seen_ && was ? nowMs - changedMs_ : 0;
        seen_ = true;
        slow_ = false;
        beats_ = beats;
        changedMs_ = nowMs;
        return was ? Event::Ended : Event::None;
    }
    if (slow_ || nowMs - changedMs_ < kSlowMs) return Event::None;
    slow_ = true;
    return Event::Began;
}

}  // namespace uagfx::stallwatch
