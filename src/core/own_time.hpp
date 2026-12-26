#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "core/callers64.hpp"

// 3.0.27-beta.73 (F179): where the renderer's thread spends a frame, by a thousand looks a second at its callers
// (host/draw_looks, core/callers64): each of our functions by the looks it was among them - with all it calls -, and
// by those where no other of ours was called from it, with the images it stood in then (the graphics driver, Windows).
// By their places in uaro-render64.exe: their names are found in the build's own table of them afterwards
namespace uagfx::owntime {

class Tally {
public:
    // A look: where the thread stood and its callers, outwards; ours: our image's index in the images
    void add(const std::vector<callers64::Caller>& calls, const std::vector<stackscan::Module>& images, int ours);
    size_t looks() const { return looks_; }
    // The lines for the log (under 1000 bytes each), the tally then begun anew. seconds: the looks' time
    std::vector<std::string> report(double seconds);

private:
    size_t looks_ = 0, lost_ = 0;  // lost: none of our functions among its callers
    std::map<std::string, size_t> stood_;  // by the image
    std::map<uint32_t, size_t> with_;      // by our function: the looks it was among the callers
    std::map<uint32_t, size_t> own_;       // the innermost of ours
    std::map<std::pair<uint32_t, std::string>, size_t> asked_;  // of those: the image it stood in, not ours
};

// 3.0.27-beta.75 (F180; .73 on TestHD 26.12: at the gates one record of a load took 174 and 194 ms, with no line of the
// log in it): the looks at the longest of a load's messages alone
class Longest {
public:
    // As Tally's, in the game's message of that number (0: in none - it waits for the next), at nowMs
    void add(uint32_t message, double nowMs, const std::vector<callers64::Caller>& calls,
             const std::vector<stackscan::Module>& images, int ours);
    std::vector<std::string> report();  // its lines; the next load's begun

private:
    struct Message {
        double from = 0.0, to = 0.0;
        Tally looks;
    };
    void over();  // the message under way: the longest so far, or left

    uint32_t message_ = 0;
    Message now_, most_;
};

}  // namespace uagfx::owntime
