#pragma once
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "core/frame_pace.hpp"

// 3.0.28-beta.38 (the owner's «ок»: rare jerks seen even at 60 fps - Meteor Storm's first pictures 49 ms, one of 60 ms
// in the first fight - and the log told how many, not on what): every long frame its own line with its parts and what
// the server had told just before it: a skill, a monster come, a ground unit, an effect - by their numbers, whether
// the first of its kind in this game. No names of players: a unit by its class alone.
namespace uagfx::jerklog {

enum class Kind : uint8_t { Cast, Skill, Unit, GroundUnit, Effect, Map };
struct Moment {
    Kind kind = Kind::Skill;
    int id = 0;
};
// What a packet of the map server tells; false: nothing of these (or shorter than it should be)
bool momentOf(uint16_t packet, const uint8_t* p, size_t size, Moment& out);

constexpr double kBeforeMs = 1500.0;  // told from this long before the frame's end
constexpr int kMostLines = 300;       // a game's

class Log {
public:
    void note(Moment m, double atMs);
    // The usual frame's length, by the frames so far (a jerk of 100 ms and more moves it no further than that)
    void frame(double ms);
    double usual() const { return usual_; }
    // "a jerk: 48.8 ms - ..., in the 1.5 s before: the skill 83 begun x2 (the first of this game, 0.31 s), ..."
    std::string line(const framepace::GameFrame& f, double endMs) const;

private:
    struct Seen {
        Moment what;
        double at = 0.0;
        bool first = false;
    };
    static constexpr size_t kKept = 128;
    std::vector<Seen> ring_;
    size_t next_ = 0;
    std::set<std::pair<Kind, int>> known_;
    double usual_ = 16.7;
};

// A frame is a jerk from here: 30 ms, on a slow PC 1.8 of its usual frames; the thread is sampled from a little sooner
double jerkFrom(double usualMs);
double sampleFrom(double usualMs);

}  // namespace uagfx::jerklog
