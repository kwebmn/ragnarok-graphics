#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>

namespace uagfx {

// 3.0.28-beta.37: the sizes of the game's own words kept by their font and letters. The game measures the name under
// the cursor with GDI on every frame (0x406C30, 0x4070C0; 2.14 ms a frame instead of 2.45 when pointing at an NPC).
// Its fonts live in one list till the game's end (0x406070 alone deletes them), so that a font's handle and the
// letters say the whole size. The words are compared whole, never by their hash alone.
class TextSizes {
public:
    struct Size {
        int32_t width = 0, height = 0;
    };
    static constexpr int kMostLetters = 512;   // longer ones are measured each time
    static constexpr size_t kMostKept = 8192;  // past it all are let go

    // `letters` UTF-16 units at `text`; null when these are not known
    const Size* find(uintptr_t font, const void* text, int letters);
    void keep(uintptr_t font, const void* text, int letters, Size size);
    size_t kept() const { return kept_.size(); }
    void clear() { kept_.clear(); }

private:
    struct Entry {
        uintptr_t font = 0;
        std::u16string text;
        Size size;
    };
    static uint64_t nameOf(uintptr_t font, const void* text, int letters);
    std::unordered_map<uint64_t, Entry> kept_;
};

}  // namespace uagfx
