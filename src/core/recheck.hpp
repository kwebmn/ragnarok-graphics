#pragma once

namespace uagfx::recheck {

// 3.0.28-beta.35 (the owner's review of the launcher): the launcher asked the site (online, the server, the news) and
// GitHub (an update) at its start alone - left open, it showed hours-old numbers and never offered an update.
enum class Why { Timer, Front };  // the five minutes' timer; the window back in front

// `since`: milliseconds since the last question; `failed`: it had no answer; `game`: the game runs - nothing is offered
bool updateDue(Why why, long long since, bool failed, bool game);
bool siteDue(Why why, long long since, bool minimised);

// The state of a question asked on a thread of its own (the caller holds the lock). A loud one (the start, a press,
// another language) shows that it asks; a quiet one leaves the last answer in sight until a new one is in.
template <class State>
struct Asked {
    State state;
    bool running = false, again = false, loud = false;

    // true: start the thread; false: one is under way - a loud question makes it ask again
    bool begin(bool quiet, const State& asking) {
        if (!quiet) {
            state = asking;
            loud = true;
        }
        if (running) {
            again = again || !quiet;
            return false;
        }
        running = true;
        return true;
    }
    // true: done; false: ask again. `keep`: no answer - a quiet question leaves the last one as it is
    bool finish(const State& got, bool keep) {
        if (again) {
            again = false;
            return false;
        }
        if (loud || !keep) state = got;
        running = loud = false;
        return true;
    }
};

}  // namespace uagfx::recheck
