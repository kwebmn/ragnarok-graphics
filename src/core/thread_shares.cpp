#include "core/thread_shares.hpp"

#include <algorithm>
#include <cstdio>
#include <map>

namespace uagfx::threadshares {

namespace {
std::string number(const char* format, double v) {
    char out[48];
    std::snprintf(out, sizeof out, format, v);
    return out;
}
}  // namespace

std::vector<Share> busiest(std::vector<Share> threads, size_t most) {
    std::map<std::string, double> by;
    for (const Share& t : threads) by[t.who] += t.cores;
    threads.clear();
    for (const auto& [who, cores] : by)
        if (cores >= 0.05) threads.push_back(Share{who, cores});
    std::stable_sort(threads.begin(), threads.end(), [](const Share& a, const Share& b) { return a.cores > b.cores; });
    if (threads.size() > most) threads.resize(most);
    return threads;
}

std::string words(const Frame& f, size_t most) {
    std::string line = number("%.1f ms - ", f.ms);
    if (f.busy >= 0.0) line += number("%.1f of ", f.busy) + std::to_string(f.processors) + " processors busy, ";
    if (f.game >= 0.0) line += number("the game %.1f of them, ", f.game);
    line += number("this program %.1f", f.own);
    const char* between = ": ";
    for (const Share& t : busiest(f.threads, most)) {
        line += between + t.who + number(" %.1f", t.cores);
        between = ", ";
    }
    return line + number("; a fixed piece of work %.0f us", f.probeUs) + number(" (%.0f usual)", f.probeUsual);
}

}  // namespace uagfx::threadshares
