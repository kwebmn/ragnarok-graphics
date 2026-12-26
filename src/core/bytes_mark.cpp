#include "core/bytes_mark.hpp"

#include <cstring>

namespace uagfx {

namespace {

// odd both: a step may be undone, so no two words go to one. Twice: after a single one a word's highest bit went to one
// bit of the lane, and that bit of the next word turned over with it hid the change
constexpr uint64_t kFirst = 0x9E3779B97F4A7C15ull, kSecond = 0xD6E8FEB86659FD93ull;

inline uint64_t step(uint64_t lane, uint64_t word) {
    const uint64_t mixed = (lane ^ word) * kFirst;
    return (mixed ^ mixed >> 32) * kSecond;
}

inline uint64_t wordAt(const uint8_t* at) {
    uint64_t word;
    std::memcpy(&word, at, sizeof word);
    return word;
}

}  // namespace

uint64_t bytesMark(const void* bytes, size_t count, uint64_t from) {
    const uint8_t* at = static_cast<const uint8_t*>(bytes);
    uint64_t mark = step(from, count);
    if (count >= 32) {  // four rows at once: none waits for another's multiplication
        uint64_t lanes[4] = {mark, mark, mark, mark};
        for (; count >= 32; count -= 32, at += 32)
            for (int k = 0; k < 4; ++k) lanes[k] = step(lanes[k], wordAt(at + 8 * k));
        for (const uint64_t lane : lanes) mark = step(mark, lane);
    }
    for (; count >= 8; count -= 8, at += 8) mark = step(mark, wordAt(at));
    uint64_t last = 0;
    if (count) std::memcpy(&last, at, count);
    return step(mark, last);
}

}  // namespace uagfx
