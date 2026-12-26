#pragma once
#include <cstdint>

// 3.0.27-beta.70 (F173; .69 on TestHD 26.12, 14 times a world of 9 maps put up: 0.5 ms of the renderer's thread a
// texture whatever its size, 270-770 of them a map - each was asked of the system with memory of its own): the own
// world's textures one after another in a few pieces of the card's memory (Direct3D 12's heaps). They come and go
// together, so a row is enough: nothing is ever put where another was
namespace uagfx::heaprow {

constexpr uint64_t kMost = 32ull << 20;   // a heap's bytes
constexpr uint64_t kAlone = 8ull << 20;   // a texture of so many: memory of its own, as before
constexpr uint64_t kBlock = 64ull << 10;  // a heap is of whole ones

// The bytes of a new heap for a texture of `bytes`; `toCome` - it and all that go up after it, nearly
uint64_t heapFor(uint64_t bytes, uint64_t toCome);

class Row {
public:
    void begin(uint64_t heap) { size_ = heap, used_ = 0; }  // a new heap of so many bytes, the one before it full
    void clear() { begin(0); }
    bool fits(uint64_t bytes, uint64_t align) const { return bytes <= size_ && from(align) <= size_ - bytes; }
    uint64_t put(uint64_t bytes, uint64_t align);  // the place in the heap (it fits)

private:
    uint64_t from(uint64_t align) const { return align > 1 ? (used_ + align - 1) / align * align : used_; }
    uint64_t size_ = 0, used_ = 0;
};

}  // namespace uagfx::heaprow
