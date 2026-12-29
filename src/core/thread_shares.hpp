#pragma once
#include <cstdint>
#include <string>
#include <vector>

// 3.0.28-beta.48 (the owner's «проверь» 29.12: 2-3 s after a town comes both programs take two or three times as long
// over a frame): with [debug] profile, who had the processor in a long frame of the renderer's
namespace uagfx::threadshares {

struct Share {
    std::string who;  // where the thread began: "uaro-render64.exe+0x1a2b"
    double cores = 0.0;
};

struct Frame {
    double ms = 0.0;
    int processors = 0;
    double busy = -1.0;  // of the processors, by all of the computer's programs; below 0 unknown
    double game = -1.0, own = 0.0;
    double probeUs = 0.0, probeUsual = 0.0;  // a fixed piece of work of the renderer's thread: now, as a rule
    double beatMs = -1.0;  // the longest silence of a thread that only wakes every ms or so; below 0 unknown
    // 3.0.29-beta.3 (the renderer's thread held 45 ms over that piece of work, the waking thread silent for 2): the
    // processor most taken by interrupts and their calls (DPC) in the frame, and whether the piece of work ran on it
    double interruptMs = -1.0;  // below 0 unknown; the system counts by some 15.6 ms
    int interruptOn = -1, probeOn = -1;  // the processors' numbers
    std::vector<Share> threads;              // this program's, in any order
};

// The threads that began at one place added up, the busiest `most` of them, none under 0.05 of a processor
std::vector<Share> busiest(std::vector<Share> threads, size_t most);

// "37.6 ms - 7.1 of 12 processors busy, the game 1.9 of them, this program 3.4: uaro-render64.exe+0x12 1.8, +0x34 1.0;
// a fixed piece of work 41 us (22 usual)"
std::string words(const Frame& f, size_t most = 6);

// 3.0.28-beta.50: the other programs' in `ms` of theirs: "some.exe 5.1, other.exe 0.6 of a processor in 400 ms"; none
// worth a word: "none of them"
std::string othersWords(std::vector<Share> programs, double ms, size_t most = 4);

}  // namespace uagfx::threadshares
