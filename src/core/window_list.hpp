#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

// The game's list of its own windows (uaRO.exe: its window manager + 0x38 - a ring of nodes: next, previous, window),
// read through `read` - 32 bits at an address, 0 where nothing can be read. No Windows here: a test gives its own.
namespace uagfx::windowlist {

constexpr size_t kMost = 4096;  // more than the game ever has: a broken ring's walk ends here

// Every window of it in turn, the last opened last: f(window) - true: enough
template <class Read, class F>
void each(uint32_t listAt, Read&& read, F&& f) {
    const uint32_t head = read(listAt);
    size_t seen = 0;
    for (uint32_t node = head ? read(head) : 0; node && node != head && seen < kMost; node = read(node), ++seen)
        if (const uint32_t w = read(node + 8); w && f(w)) return;
}

// The windows of a class (their first 32 bits its table's address), in the list's order
template <class Read>
std::vector<uint32_t> ofClass(uint32_t listAt, uint32_t cls, Read&& read) {
    std::vector<uint32_t> out;
    each(listAt, read, [&](uint32_t w) {
        if (read(w) == cls) out.push_back(w);
        return false;
    });
    return out;
}

// 3.0.27-beta.80 (F192): the game's windows held out of sight while the driver shows its own card in their place -
// every one of them. Choosing a character opens a «Please wait...», the map server's address another behind it: the
// first alone was hidden, and the other stood in its old look beside the card for the whole way into the world (24
// pictures in a row, 26.12).
// `shown` tells whether a window shows, `show` shows it or not - false when it cannot be written.
class Held {
public:
    // Every window of `now` out of sight; how many of them showed
    template <class Shown, class Show>
    int hide(const std::vector<uint32_t>& now, Shown&& shown, Show&& show) {
        keepOnly(now);
        int hidden = 0;
        for (const uint32_t w : now) {
            if (!shown(w) || !show(w, false)) continue;
            ++hidden;
            if (std::find(hidden_.begin(), hidden_.end(), w) == hidden_.end()) hidden_.push_back(w);
        }
        return hidden;
    }
    // Those of `now` hidden here in sight again: the driver's card is off
    template <class Show>
    void giveBack(const std::vector<uint32_t>& now, Show&& show) {
        keepOnly(now);
        for (const uint32_t w : hidden_) show(w, true);
        hidden_.clear();
    }

private:
    // one closed by the game is forgotten: its place in the memory may be another window's by now
    void keepOnly(const std::vector<uint32_t>& now) {
        const auto gone = [&](uint32_t w) { return std::find(now.begin(), now.end(), w) == now.end(); };
        hidden_.erase(std::remove_if(hidden_.begin(), hidden_.end(), gone), hidden_.end());
    }
    std::vector<uint32_t> hidden_;
};

}  // namespace uagfx::windowlist
