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

enum class Take : uint8_t { No, Wait, GiveUp };
// `loader`: the map's model loader made (0x74A874 set); `made`: the manager made (0x74BB84 bit 0); `inCall`: this
// thread holds the driver's own lock (inside a DirectDraw call): given up for the wait (enterBeside) - the loader
// inside Get may wait for it (R-STGQE9: 3.0.18-beta.145's wait froze the game entering comodo)
Take take(bool loader, bool made, bool inCall);

// 3.0.29-beta.82 (R-HDHEGY: Alt+D pressed as prontera's models loaded; the check of .81: a mercenary's window open
// again on a new map - the game stood for ever): a window of the game's made in the driver's frame takes its pictures
// from the cache, the driver's lock held - while the loader had the cache and waited for the driver's lock to make a
// texture. The game's lock for a thread that may hold the driver's: never waited for with it held. Given up as many
// times as it was taken, taken again as often once the cache is ours - safe in that order: no thread with the driver's
// lock waits for the cache now.
template <class Game, class Driver>
void enterBeside(Game& game, Driver& driver) {
    if (game.tryEnter()) return;
    const int held = driver.timesHeld();
    for (int i = 0; i < held; ++i) driver.unlock();
    game.enter();
    for (int i = 0; i < held; ++i) driver.lock();
}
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
// - the sixth: Get itself, its waits inside a DirectDraw call alone
constexpr size_t kTaking = 5, kFunctions = 6;
struct Tally {
    uint32_t loader = 0;              // the load counted: its loader's handle (0: none now)
    uint32_t n[kFunctions] = {};      // each function's waits in it
};
// The loader seen now (0: none): true when it is another than the one counted - its counts start anew
bool seen(Tally& t, uint32_t loader);
// The function's wait in this load (from 1) - 0 for one past them
uint32_t count(Tally& t, uint32_t loader, size_t fn);

// 3.0.28-beta.41 (a jerk of 125-156 ms at each entering of prontera): a town's first picture asks the cache some 45
// times and stood 1-2 ms at each, a whole model of the loader's being read under the lock. The game's thread waits
// once: from then to its frame's end the loader stands before its next file, out of the lock. Never for long:
// kMostHeldMs at a time, kMostLoadMs a load - then the two go as the game has them
constexpr double kMostHeldMs = 100.0, kMostLoadMs = 250.0;
class Gate {
public:
    // The game's thread found the lock busy: true when the loader is held from now
    bool asked(uint32_t loader, double nowMs);
    // Its frame ended: true when the loader was held
    bool frameEnd(double nowMs);
    // How long the loader has to stand yet, ms (0: it goes on)
    double left(double nowMs) const;
    void gone();  // no loader now: the next one's handle may be the same number
    double heldMs() const { return heldMs_; }  // in this load, the holds ended

private:
    void end(double nowMs);
    uint32_t loader_ = 0;
    bool closed_ = false;
    double since_ = 0, until_ = 0, heldMs_ = 0;
};
const Fn& getter();  // Get 0x5131F0's first instructions

}  // namespace uagfx::reslock
