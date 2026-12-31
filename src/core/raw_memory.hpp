#pragma once
#include <memory>
#include <new>
#include <utility>

namespace uagfx {

// 3.0.29-beta.46: a vector's memory left as it is where the vector grows by itself (resize) - no zeros written there
// first, by one thread, only to be written over: a map's two great meshes are 69 and 74 MB. Who resizes one so writes
// all of it (resize(count, value) fills it as ever)
template <typename T>
struct RawMemory : std::allocator<T> {
    template <typename U>
    struct rebind {
        using other = RawMemory<U>;
    };
    RawMemory() = default;
    template <typename U>
    RawMemory(const RawMemory<U>&) {}
    template <typename U>
    void construct(U* at) {
        ::new (static_cast<void*>(at)) U;
    }
    template <typename U, typename... Args>
    void construct(U* at, Args&&... args) {
        ::new (static_cast<void*>(at)) U(std::forward<Args>(args)...);
    }
};

}  // namespace uagfx
