#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace uagfx::itempick {

// 3.0.18-beta.155 (the owner: things picked with Ctrl and moved together, and so everywhere):
// the things picked in a window of things, by their places (the game's item index) - Ctrl+click toggles one,
// Shift+click all from the last clicked to this one in the order shown, Ctrl+A all shown
class Picked {
public:
    void toggle(int index);
    void range(const std::vector<int>& shown, int index);  // the last clicked .. index (both in `shown`)
    void all(const std::vector<int>& shown);
    void keepOnly(const std::vector<int>& there);  // those gone from the window let go
    void clear();
    bool has(int index) const;
    size_t count() const { return picked_.size(); }
    const std::vector<int>& list() const { return picked_; }

private:
    std::vector<int> picked_;
    int last_ = -1;
};

// 3.0.22-beta.7 (a player: Alt+right click moves a thing without dragging; the owner: «делай» - a stack whole, no
// «how many»): a batch's pace - one thing a step, kStepMs apart. 3.0.29-beta.52: and nothing besides - it answered the
// game's «how many» with «all of it» too, which our own packets (3.0.26-beta.32) never bring: only one the player had
// open meanwhile, in a trade or a shop, a whole stack given away for them
constexpr uint64_t kStepMs = 250;
struct Pace {
    uint64_t next = 0;  // the next move's time (0: at once)
};
// A frame of a batch at `now` with `left` things still queued: the next one moved when it is its time (`move` takes it
// off the queue). False: no batch runs
bool step(Pace& p, uint64_t now, size_t left, const std::function<void()>& move);

}  // namespace uagfx::itempick
