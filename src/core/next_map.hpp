#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace uagfx::nextmap {

// 3.0.27-beta.69 (F168; the owner's PC 25.12: a map there in 0.3 s, the world past its edges 3-6 s after it; the
// players' logs: 63 % of the ways off a map a portal, half of the maps left within 29 s): the map the player is likely
// to go to next, by the ways off this one (the reference's) - win/gpu/map_world reads it before they come there. Over
// the 2 565 straight walks from a door to another one of the 180 maps with neighbours it is known 5 s ahead in 96 %.
struct Door {
    int x = 0, y = 0;  // the cell
    std::string to;    // the map it leads to
};

constexpr float kReach = 90.0f;   // cells of walk to a door: some 10 s of it
constexpr float kKeep = 110.0f;   // the one expected is kept so far
constexpr float kNearer = 1.25f;  // another door takes over nearer by a quarter and kNearerBy cells
constexpr float kNearerBy = 5.0f;

class Chooser {
  public:
    // the player at the cell (x, y) of the map `here`: the map to expect next, "" none. The nearest door's - those to
    // maps under the sky first (core/outdoors): theirs is the world that takes long
    const std::string& at(const std::string& here, const std::vector<Door>& doors, int x, int y);

  private:
    std::string here_, next_;
};

// The computer as it is now, and why no map is read ahead on it: too few of the processor's threads, the battery, too
// little memory free - a big map's read takes 0.7 GB at its height and 0.16 once made; one begun (`begun`) needs no
// more than to go on
struct Machine {
    unsigned threads = 0;
    uint64_t freeMb = 0;
    bool battery = false;
};
constexpr unsigned kThreads = 4;
constexpr uint64_t kFreeMb = 2048, kLeftMb = 768;
enum class WhyNot { None, Threads, Battery, Memory };
WhyNot whyNot(const Machine& m, bool begun);
const char* word(WhyNot w);  // for the log

}  // namespace uagfx::nextmap
