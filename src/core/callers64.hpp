#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/stack_scan.hpp"

// 3.0.27-beta.73 (F179: the renderer's thread 8-9 ms a frame in a town's 3D view, and no line of the log to tell on
// what): a 64-bit thread's callers by its images' own unwind tables (.pdata: how each function moved the stack's top
// and where it put the registers it keeps), over a copy of its stack - the thread runs on meanwhile. No stale calls
// among them, as there are where core/stack_scan looks for return addresses alone; lost only where a thread was
// caught in a function's last instructions
namespace uagfx::callers64 {

struct Registers {
    uint64_t rip = 0;
    uint64_t of[16] = {};  // by the instructions' numbers: 4 the stack's top, 5 rbp
};

struct Caller {
    int image = -1;         // its index in the images
    uint32_t function = 0;  // where its function begins, from the image's start; 0: in none of its table's
    uint32_t place = 0;     // from the image's start
};

class Walker {
public:
    Walker(stackscan::ReadFn read, void* context) : read_(read), context_(context) {}
    // Where the thread stands and its callers, outwards, `most` at most. words: its stack's, from its top (of[4])
    std::vector<Caller> walk(Registers r, const uint64_t* words, size_t count,
                             const std::vector<stackscan::Module>& images, size_t most);

private:
    struct Function {
        uint32_t begin = 0, end = 0, info = 0;
    };
    enum class Did : uint8_t { Pushed, Took, SetFrame, Saved, Other };
    struct Step {  // an instruction of the function's beginning
        uint8_t after = 0;  // done from so many bytes of the function on
        Did did = Did::Other;
        uint8_t which = 0;   // the register
        uint32_t bytes = 0;  // taken off the stack's top, or the register's place in the frame
    };
    struct Frame {
        bool known = false;
        uint8_t frame = 0;    // the register that keeps the frame's place, 0 none
        uint32_t offset = 0;  // so far under it
        std::vector<Step> steps;  // the last one first
        Function rest;        // what it goes on with (a function in pieces), its info 0: nothing
    };
    struct Image {
        std::vector<Function> functions;            // by their places, as Windows wants them
        std::unordered_map<uint32_t, Frame> frames;  // by the place of their unwind info
    };
    Image& imageOf(const stackscan::Module& m);
    const Frame& frameOf(Image& image, uint64_t base, uint32_t info);
    bool bytesAt(uint64_t at, void* out, size_t size) const {
        return read_(context_, at, static_cast<uint8_t*>(out), size);
    }

    stackscan::ReadFn read_;
    void* context_;
    std::unordered_map<std::string, Image> images_;  // by their names and places
};

}  // namespace uagfx::callers64
