#include "core/voice_cut.hpp"

namespace uagfx::voicecut {
namespace {

// The phrase under way ends at window `end` (not kept): `out` when it had enough speech
bool finish(Cutter& c, uint64_t from, uint64_t end, Phrase& out) {
    const bool enough = c.speech >= c.minSpeech;
    c.speaking = false;
    c.run = 0;
    c.speech = 0;
    c.lastEnd = end;
    if (!enough) {
        ++c.faded;
        return false;
    }
    out.from = from * uint64_t(kWindow);
    out.to = end * uint64_t(kWindow);
    return true;
}

}  // namespace

bool Cutter::push(float probability, Phrase& out) {
    const uint64_t i = windows++;
    if (!speaking) {
        if (probability < on) {
            run = 0;
            return false;
        }
        if (++run < startWindows) return false;
        speaking = true;
        firstSpeech = i + 1 - uint64_t(run);
        lastSpeech = i;
        speech = run;
        run = 0;
        // its margin before, but never back into the phrase before it (a long one cut at 15 s)
        start = firstSpeech >= uint64_t(preWindows) ? firstSpeech - uint64_t(preWindows) : 0;
        if (start < lastEnd) start = lastEnd;
        return false;
    }
    if (probability >= off) {
        lastSpeech = i;
        run = 0;
        if (probability >= on) ++speech;
    } else {
        ++run;
    }
    if (i + 1 - start >= uint64_t(kMostWindows)) return finish(*this, start, i + 1, out);  // 15 s: cut here
    if (run >= endWindows) return finish(*this, start, lastSpeech + 1 + uint64_t(postWindows), out);
    return false;
}

bool Cutter::flush(Phrase& out) {
    if (!speaking) {
        run = 0;
        return false;
    }
    uint64_t end = lastSpeech + 1 + uint64_t(postWindows);
    if (end > windows) end = windows;
    return finish(*this, start, end, out);
}

}  // namespace uagfx::voicecut
