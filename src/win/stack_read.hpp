#pragma once
#include <windows.h>

#include <cstring>

#include "core/stack_words.hpp"

// 3.0.29-beta.69: a stopped thread's stack copied - one way for the driver's samplers and the renderer's
namespace uagfx::win {

inline bool stackRegion(uint64_t at, stackwords::Region& out) {
    MEMORY_BASIC_INFORMATION m{};
    if (!VirtualQuery(reinterpret_cast<const void*>(uintptr_t(at)), &m, sizeof m)) return false;
    const bool there = m.State == MEM_COMMIT;
    out.base = uint64_t(uintptr_t(m.BaseAddress)), out.size = m.RegionSize;
    out.guard = there && (m.Protect & PAGE_GUARD) != 0;
    out.open = there && !(m.Protect & (PAGE_GUARD | PAGE_NOACCESS | PAGE_EXECUTE));
    return true;
}

// The thread's words from its stack's top on into `to`, `most` bytes at most; zeros where it has written none yet (as
// a page never written to reads). How many bytes, 0: none. No lock and no memory asked for: it stands still meanwhile
inline size_t copyStack(uint64_t stackTop, void* to, size_t most) {
    const stackwords::Words w = stackwords::readable(stackTop, most, stackRegion);
    if (!w.bytes) return 0;
    char* const out = static_cast<char*>(to);
    std::memset(out, 0, w.blank);
    std::memcpy(out + w.blank, reinterpret_cast<const void*>(uintptr_t(stackTop + w.blank)), w.bytes);
    return w.blank + w.bytes;
}

}  // namespace uagfx::win
