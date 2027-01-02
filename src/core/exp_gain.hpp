#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "core/game_camera.hpp"

namespace uagfx::expgain {

// 3.0.11-beta.237 (the owner: «когда убиваешь моба там где полоски временно показывалось на сколько добавилось опыта и
// над мобом было типа + столько то опыта»): the experience a kill gave - over the monster that died, rising and fading,
// and by the bars at the screen's bottom for a while. The server sends the character's experience whole (0x00b1, type
// 1 base, 2 job) and the monster's death (0x0080 type 1) in either order: a gain and a kill of the character's (a
// monster it hit) close in time are one; a gain with no kill (the party's share, a quest) shows by the bars only.
// 3.0.29-beta.77: one skill kills several at once - each with its own over it
constexpr uint64_t kPairMs = 1500;   // a kill and a gain this close are one
constexpr uint64_t kAtOnceMs = 50;   // these came together: whose is whose by their order
constexpr size_t kMostShown = 24;    // over the monsters at once, the last ones
constexpr uint64_t kPileMs = 300;    // fallen near one another this close in time: one number for them all (Room)
constexpr uint64_t kGainWaitMs = 400;  // a gain waits for its kill this long before it shows alone
constexpr uint64_t kFloatMs = 1600, kFadeMs = 600;  // over the monster: rising this long, fading its last part
constexpr uint64_t kKeptMs = 2500;  // 3.0.29-beta.62: known this long (core/exp_digits' way is the longer)
constexpr uint64_t kLabelMs = 3000;  // by the bars
constexpr uint64_t kSwingMostMs = 2000;  // 3.0.11-beta.246: a hit's swing taken at most this long
constexpr float kRise = 36;          // game pixels risen over kFloatMs

// Where the monster died: over its head as the screen had it, the game's pixels. 3.0.29-beta.62: and its feet in the
// world (`rhw` theirs on the screen then), the head's way from them - the number stays by the place as the camera
// goes on, as the game's own damage does
struct Place {
    float x = 0, y = 0;
    bool world = false;  // the rest is known
    float feet[3] = {};
    float dx = 0, dy = 0, rhw = 0;
};
Place placeOf(const float feet[3], float x, float y, const float view[12], const camera::Projection& p);
// ... on the screen of this view; false: behind the eye
bool seenAt(const Place& at, const float view[12], const camera::Projection& p, float& x, float& y);

struct Floater {
    Place at;
    long long base = 0, job = 0;
    uint64_t ms = 0;
    int kills = 1;  // 3.0.29-beta.78: of so many monsters, `at` the middle of them
};
// 3.0.29-beta.78 (seen live: two monsters a cell apart, one's numbers over the other's): how far apart two kills'
// places must be for the numbers of both to be read, the game's pixels - for a gain and one like it; of two unlike ones
// the mean. Nearer ones are one number
struct Room {
    float across = 40, down = 25;
};
using RoomOf = std::function<Room(long long base, long long job)>;
struct Gain {
    long long base = 0, job = 0;
    uint64_t ms = 0;  // 0 none
};
using Label = Gain;  // by the bars

class Tracker {
public:
    // 3.0.11-beta.246 (R-Q2C54N «строка опыта появляется перед тем как моб убит»): the server deals a hit at once,
    // the game shows it after the swing - `shownAt` when the game shows this hit; a gain from the kill waits for it
    void hit(uint32_t target, uint64_t shownAt = 0);  // the character hit it, or its companion
    bool died(uint32_t id, uint64_t* shownAt = nullptr);  // true: one it hit (its place next, by killedAt)
    void killedAt(const Place& at, uint64_t ms, uint64_t shownAt = 0);
    void gained(bool job, uint32_t value, uint64_t ms);  // 0x00b1: what it gave (core/exp_count), 0 nothing
    // Pairs the gains with the kills; the floaters and the label from them. `room` as the numbers look now
    void step(uint64_t ms, const RoomOf& room = {});
    const std::vector<Floater>& floaters() const { return floaters_; }
    const Label& label() const { return label_; }
    // 3.0.29-beta.74: known and not shown yet - its kill looked for, or the game still to show the death
    Gain waiting() const;
    void reset();  // another character

private:
    struct Kill {
        Place place;
        uint64_t ms = 0, at = 0;  // the packet's; when the game shows the death
        uint32_t turn = 0;        // its place among all the gains and the kills heard
    };
    struct Heard {  // a gain, gathering: a kill's base and job come as two packets
        Gain gain;
        bool has[2] = {};
        uint32_t turn = 0;
    };
    std::map<uint32_t, uint64_t> hit_;  // when the game shows the last hit
    std::vector<Kill> kills_;
    std::vector<Heard> gains_;
    uint32_t turn_ = 0, killTurn_ = 0;  // the last one's, the last kill's
    std::vector<Floater> floaters_;
    Label label_;
    struct Due {  // paired, waiting for the game to show the death
        Gain gain;
        Kill kill;
        bool killed = false;
        uint64_t at = 0;
    };
    std::vector<Due> due_;
    void pair();
    void show(const Gain& g, const Kill* k);
    void gather(const RoomOf& room);
};

// Rising and fading: its offset up (game pixels) and its opacity at `ms`; opacity 0 gone
float rise(const Floater& f, uint64_t ms);
float opacity(uint64_t at, uint64_t ms, uint64_t whole, uint64_t fade);
// «+1 234 Base · +567 Job» (a part without a gain left out); `share` with each one's part of its level («(0,05 %)»)
std::string text(long long base, long long job, char decimal, double baseOfLevel = -1, double jobOfLevel = -1);

}  // namespace uagfx::expgain
