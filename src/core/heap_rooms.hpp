#pragma once
#include <cstdint>
#include <vector>

// 3.0.27-beta.73 (F176: 0.5 ms of the renderer's thread for every texture the game makes, whatever its size, 300-600 a
// map - each was asked of the system with memory of its own): the game's textures in shared pieces of the card's memory
// (Direct3D 12's heaps), as the own world's are since .70 (core/heap_row). They come and go one by one, so a place let
// go is the next one's: a heap is a row of 64 KB blocks, taken or free. The first heap with room is taken from, so the
// later ones empty and go back to the system.
namespace uagfx::heaprooms {

constexpr uint64_t kBlock = 64ull << 10;  // where a texture may begin
constexpr int kBlocks = 256;              // a heap's: 16 MB
constexpr uint64_t kAlone = 8ull << 20;   // a texture of so many bytes: memory of its own, as before

struct Room {
    int heap = -1;  // -1: no room
    int first = 0, count = 0;  // its blocks
    bool used = false;         // another's texels lay there: nothing of them may be seen
    explicit operator bool() const { return heap >= 0; }
    uint64_t at() const { return uint64_t(first) * kBlock; }
};

class Rooms {
public:
    Room take(uint64_t bytes);  // none: no heap has it - open() one and take again
    int open();                 // a new heap, all of it free: its number (one closed before first)
    void give(const Room& r);
    // The heaps with nothing in them but `spare` of them, closed: the caller lets their memory go
    std::vector<int> close(int spare);
    int heaps() const;     // open
    int blocks() const { return taken_; }  // taken, of all

private:
    struct Heap {
        uint64_t taken[kBlocks / 64] = {}, ever[kBlocks / 64] = {};
        int count = 0;       // blocks taken
        int most = kBlocks;  // no longer run of free ones than this
        bool open = false;
    };
    static bool bit(const uint64_t* of, int k) { return of[k / 64] >> (k % 64) & 1; }
    std::vector<Heap> heaps_;
    int taken_ = 0;
};

}  // namespace uagfx::heaprooms
