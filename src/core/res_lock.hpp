#pragma once
#include <cstddef>
#include <cstdint>

// 3.0.24-beta.151 (malangdo: everyone's game crashed entering it, R-5DXTJP, R-VWW92M; before them R-WS4ETW, R-NE7JVF,
// R-5AVFXF - 3.0.23-beta.4/.12 only made one of the crash's places safe): uaRO.exe's resource manager (g_resMgr
// 0x74BAD8) keeps its files in std::maps and takes its lock (+0x40) only in Get 0x5131F0 - the map's model loader
// thread (FUN_004ea130, made by FUN_004ea9a0, its handle 0x74A874 until the world is cleaned up) loads through it while
// the game's thread unloads old files from the same maps with no lock: a node taken out while the loader walks the map.
// Malangdo has 1499 models - the longest load, so the crash came there. The game's five functions that touch the maps
// with no lock now take the game's own lock while a loader is there (win/resource_lock).
namespace uagfx::reslock {

enum class Take : uint8_t { No, Try, Wait };
// `loader`: the map's model loader made (0x74A874 set); `made`: the manager made (0x74BB84 bit 0); `inCall`: this
// thread holds the driver's own lock (inside a DirectDraw call): never waited for there - the loader inside Get may wait
// for the driver's lock (R-STGQE9: 3.0.18-beta.145's wait froze the game entering comodo)
Take take(bool loader, bool made, bool inCall);
// Whether the n-th wait (from 1) goes to the log: the first 5, then each hundredth
bool tell(uint32_t n);

// One of the game's functions: its address, its first instructions (copied to run the rest), its stack arguments
// (thiscall: 0 or 1), what it does in the log's words
struct Fn {
    uint32_t at;
    const uint8_t* code;
    uint8_t size;
    uint8_t args;
    const char* what;
};
const Fn* functions(size_t& count);

// 3.0.24-beta.152 (the .151 log: its first five lines all prontera's «a file's check», malangdo's waits not told): the
// waits counted for each load of a map's models (its loader's handle; none between two maps) and each function apart
constexpr size_t kFunctions = 5;
struct Tally {
    uint32_t loader = 0;              // the load counted: its loader's handle (0: none now)
    uint32_t n[kFunctions] = {};      // each function's waits in it
};
// The loader seen now (0: none): true when it is another than the one counted - its counts start anew
bool seen(Tally& t, uint32_t loader);
// The function's wait in this load (from 1) - 0 for one past the five
uint32_t count(Tally& t, uint32_t loader, size_t fn);

}  // namespace uagfx::reslock
