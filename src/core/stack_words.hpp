#pragma once
#include <cstddef>
#include <cstdint>

// 3.0.29-beta.69 (R-RB5EUQ, 1.01.2027: the game gone with its own crash window as the first map came - error 0x80000001
// in our sampling thread): which of a stopped thread's stack may be read. A stack grows by its guard page: the first
// word its own thread touches there opens it and makes the next one the guard. Read by another thread that page is an
// error there - and a guard no more, the stack could not grow on. A thread stopped just as it let its stack down onto
// that page has written nothing there yet
namespace uagfx::stackwords {

struct Region {  // from an asked address's page on, all of one kind
    uint64_t base = 0, size = 0;
    bool open = false;   // there and to be read, the guard page not
    bool guard = false;  // a stack's guard page
};
using AskFn = bool (*)(uint64_t at, Region& out);  // false: not known

struct Words {
    size_t blank = 0;  // from the stack's top on: nothing written there yet (on the guard page)
    size_t bytes = 0;  // after them: to be read, all in one region; 0: nothing at all
};
Words readable(uint64_t stackTop, size_t most, AskFn ask);  // blank and bytes: `most` together at most

}  // namespace uagfx::stackwords
