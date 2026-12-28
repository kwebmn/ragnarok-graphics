#pragma once
#include <algorithm>
#include <cstdint>

namespace uagfx::thirdlist {

// 3.0.28-beta.24 (measured 28.12, an RTX 5060 Ti, the 3D view with no limit: a third list in flight +16 % frames in
// Prontera, Payon and a field, a picture ready on the card 1.5 ms sooner after its drawing began). That is where the
// processor holds the frame. A card at work the whole time gains nothing by a longer queue and shows each frame later:
// there two lists as before
struct State {
    bool room = true;     // the card has time left
    int row = 0;          // windows in a row that speak for the other answer
    int need = kNeedFirst;  // so many of them till it has room again
    uint64_t busyAt = 0;  // found busy last

    static constexpr int kNeedFirst = 6;
};

constexpr double kBusy = 0.93, kRoom = 0.75;  // the card's work of the time gone by
constexpr int kNeedMost = 240;
constexpr uint64_t kSoonMs = 30000;  // busy again so soon: twice as many windows asked for

// A window of about half a second: the card's work in it (0 or below: not measured), its length, the frames shown for
// one of the game (DLSS frame generation; 0 or 1: none). True: a third list may be used
inline bool judge(State& s, double gpuMs, double windowMs, double shown, uint64_t nowMs) {
    if (gpuMs <= 0 || windowMs <= 0 || shown > 1.05) return false;
    const double share = gpuMs / windowMs;
    if (s.room) {
        s.row = share > kBusy ? s.row + 1 : 0;
        if (s.row >= 2) {
            s.need = s.busyAt && nowMs - s.busyAt < kSoonMs + uint64_t(s.need) * 500
                         ? std::min(s.need * 2, kNeedMost) : State::kNeedFirst;
            s.room = false, s.row = 0, s.busyAt = nowMs;
        }
    } else {
        s.row = share < kRoom ? s.row + 1 : 0;
        if (s.row >= s.need) s.room = true, s.row = 0;
    }
    return s.room;
}

}  // namespace uagfx::thirdlist
