#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>

// 3.0.27-beta.78 (F184; the owner's PC, 26.12): half of the tenth of a second between a map left and the next one's
// loading picture went into that very picture - a JPEG of 1920x1080, a megabyte - unpacked on the game's thread. The
// next one is unpacked ahead while the map is played (win/loading_ahead): here which one that is, and a JPEG as the
// game's bitmap holds it
namespace uagfx::loadingpicture {

// The picture the game's loading window shows next (uaRO.exe 0x46B4EF): of its list's `count` one after another -
// `shown` of them since its first -, after the last one loading00.jpg by a name of its own, then the list again; with
// /loading any of the list, by `dice`; with no list that one always
constexpr int kDefault = -1;
int next(int count, int shown, bool random, uint32_t dice);

struct Texels {
    int width = 0, height = 0;
    struct Free {
        void operator()(uint32_t* p) const;
    };
    std::unique_ptr<uint32_t, Free> argb;  // width x height
    size_t bytes() const { return size_t(width) * size_t(height) * sizeof(uint32_t); }
};
// As the game's own loader makes them (0x42BF50): whole colours, the one its pictures are cut out by clear. False: not
// a JPEG, or no memory for it
bool unpack(const uint8_t* jpg, size_t size, Texels& out);

}  // namespace uagfx::loadingpicture
