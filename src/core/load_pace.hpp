#pragma once
#include <cstddef>

// 3.0.27-beta.75 (F180; .72 and .73 on TestHD 26.12: 40-200 ms of the renderer's thread a load, at the gates more than
// the game itself took): uaRO.exe draws its loading picture anew for each per cent of a map's models - some 100 a load,
// 85 draws each -, and all of them were played by the renderer though ten a second are shown (3.0.2-beta.13). Now the
// game is asked before it draws one: those no one would see are not drawn at all - none of its time or of the driver's
// either, on Direct3D 11 too -, and what it wrote into its textures meanwhile goes on to the renderer by itself
namespace uagfx::loadpace {

constexpr double kApartMs = 100.0;           // from one loading picture to the next
constexpr size_t kSentBytes = 1024u * 1024;  // of texels: sent on without a picture

inline bool sends(size_t bytes) { return bytes >= kSentBytes; }

class Pace {
public:
    // A map begins to load: its first picture at once. `start`: the game's map starts so far (win/map_start)
    void begin(unsigned start = 0) {
        *this = Pace{};
        start_ = start;
    }
    void of(unsigned start) {  // asked before the driver saw a picture of that load: it begins here
        if (start != start_) begin(start);
    }
    // A per cent passed at `ms` (one clock, milliseconds): does the game draw its picture?
    bool draws(double ms) {
        if (!due(ms)) {
            ++left_;
            return false;
        }
        shown(ms);
        return let_ = true;
    }
    // One is here to be shown: the game drew it because draws() let it, or (the map start's own first one; another
    // build of the game, its per cents not asked for) by the time since the last one
    bool shows(double ms) {
        if (let_) {
            let_ = false;
            return true;
        }
        if (!due(ms)) return false;
        shown(ms);
        return true;
    }
    unsigned left() const { return left_; }  // the per cents whose picture was not drawn

private:
    bool due(double ms) const { return !any_ || ms - last_ >= kApartMs; }
    void shown(double ms) {
        last_ = ms;
        any_ = true;
    }

    unsigned start_ = 0;
    double last_ = 0.0;
    bool any_ = false;
    bool let_ = false;
    unsigned left_ = 0;
};

}  // namespace uagfx::loadpace
