#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/equip_window.hpp"
#include "core/item_actions.hpp"

namespace uagfx::equipsets {

// 3.0.18-beta.154 (the owner: ideas from the later clients - their Equip Switch): «Спорядження»'s sets - what is worn
// kept (each slot's thing by its number, refine and cards: the bag's places change), put on again by one press: what
// is worn already left, what the set has not taken off (.220, the owner: «снимать»), each other thing found in the bag
// (the same refine and cards first, else the same number and refine) and worn at its slot
constexpr int kSets = equipwin::kSetRows;
struct Thing {
    int slot = 0, id = 0, refine = 0;
    int cards[4] = {};
};
struct Set {
    std::vector<Thing> things;
    std::string text() const;  // «slot id refine c1 c2 c3 c4» a line
    static Set parse(const std::string& text);
};
Set capture(const equipwin::Worn now[equipwin::kSlots]);
// The three of a character as its file has them: each after its number («#1»)
using Sets = std::array<Set, kSets>;
std::string textOf(const Sets& sets);
Sets setsOf(const std::string& text);

struct Owned {  // a thing of the bag
    int index = 0, id = 0, refine = 0;
    int cards[4] = {};
    bool worn = false;        // it serves no set: worn already (the arrows - the gear worn is not in the bag)
    bool identified = true;   // 3.0.29-beta.55: one not identified cannot be put on
};
struct Step {
    int index = 0;    // the bag's place
    uint32_t at = 0;  // where (the slot's bit)
    int slot = 0;
    bool off = false;  // 3.0.18-beta.220: taken off (the slot's thing), not worn
};
// 3.0.29-beta.55: a ring serves in either hand (the set's two worn the other way round are the same set; they were
// told «not in the bag»); a hand's thing in its own hand alone
std::vector<Step> plan(const Set& set, const std::vector<Owned>& bag, const equipwin::Worn now[equipwin::kSlots]);
// 3.0.18-beta.219: all of it worn now and nothing else (an empty one: no)
bool wornNow(const Set& set, const equipwin::Worn now[equipwin::kSlots]);
// The set's things neither worn nor in the bag (sold, stored, dropped) - told after it is put on
std::vector<Thing> missing(const Set& set, const std::vector<Owned>& bag, const equipwin::Worn now[equipwin::kSlots]);

// 3.0.29-beta.55: a set being put on - each thing asked for when the server has answered the one before. The game's
// own way (its mode's 0x14 and 0x15) drops one asked for sooner without a word, and they went to it 150 ms apart: on
// a slow line a part of the set stayed in the bag
class PuttingOn {
public:
    void begin(int set, std::vector<Step> steps) {
        set_ = set, steps_ = std::move(steps), at_ = 0, asked_ = false;
    }
    void stop() { set_ = -1; }
    bool on() const { return set_ >= 0; }
    int set() const { return set_; }
    // Each frame. waits(index): the server has not answered about that thing yet; ask(step) asks it. True once, when
    // it is over: all of it answered, or no answer in the time an action waits, or the line lost
    template <class Waits, class Ask>
    bool turn(uint32_t now, const Waits& waits, const Ask& ask) {
        using itemactions::Result;
        if (!on()) return false;
        if (asked_) {
            const bool late = now - askedAt_ >= itemactions::kTimeoutMs;
            if (!late && waits(steps_[at_].index)) return false;
            asked_ = false;
            at_ = late ? steps_.size() : at_ + 1;
        }
        if (at_ < steps_.size()) {
            const Result r = ask(steps_[at_]);
            if (r == Result::Sent) asked_ = true, askedAt_ = now;
            if (r == Result::Sent || r == Result::Busy) return false;  // Busy: the player's own press on it first
        }
        stop();
        return true;
    }

private:
    int set_ = -1;
    std::vector<Step> steps_;
    size_t at_ = 0;
    bool asked_ = false;
    uint32_t askedAt_ = 0;
};

}  // namespace uagfx::equipsets
