#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace uagfx {

// 3.0.27-beta.74 (F179): bytes as a number, quickly (32 of them at a time), to tell whether a picture's are the last
// one's; `from` the number of those before them. No safeguard against bytes made to have the same
uint64_t bytesMark(const void* bytes, size_t count, uint64_t from = 0);

// Work done over a picture's bytes, a part of it each picture: whether all of it is done - the same mark (0: not known)
// of as many things came `times` times before this one, one right after another
class Settled {
public:
    bool after(int times, uint64_t mark, size_t many) {
        const bool again = mark && mark == mark_ && many == many_;
        mark_ = mark, many_ = many;
        came_ = again ? std::min(came_ + 1, times) : 0;
        return came_ >= times;
    }
    void forget() { mark_ = 0; }

private:
    uint64_t mark_ = 0;
    size_t many_ = 0;
    int came_ = 0;
};

}  // namespace uagfx
