#include "core/own_time.hpp"

#include <algorithm>
#include <cstdio>
#include <set>

namespace uagfx::owntime {

namespace {

constexpr size_t kLine = 900;       // a line's bytes, about
constexpr size_t kFunctions = 120;  // told of each kind

template <class Key>
std::vector<std::pair<Key, size_t>> longest(const std::map<Key, size_t>& of) {
    std::vector<std::pair<Key, size_t>> sorted(of.begin(), of.end());
    std::stable_sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    return sorted;
}

std::string share(size_t part, size_t whole) {
    char s[24];
    std::snprintf(s, sizeof s, " %.1f%%", whole ? 100.0 * double(part) / double(whole) : 0.0);
    return s;
}

}  // namespace

void Tally::add(const std::vector<callers64::Caller>& calls, const std::vector<stackscan::Module>& images, int ours) {
    ++looks_;
    if (!calls.empty()) ++stood_[images[size_t(calls[0].image)].name];
    std::set<uint32_t> once;  // one that calls itself: one look all the same
    for (const callers64::Caller& c : calls) {
        if (c.image != ours || !c.function) continue;
        if (once.empty()) {
            ++own_[c.function];
            if (calls[0].image != ours) ++asked_[{c.function, images[size_t(calls[0].image)].name}];
        }
        if (once.insert(c.function).second) ++with_[c.function];
    }
    lost_ += once.empty() ? 1 : 0;
}

std::vector<std::string> Tally::report(double seconds) {
    std::vector<std::string> lines;
    if (!looks_) return lines;
    char s[160];
    const bool whole = seconds >= 1.0;  // 3.0.27-beta.75: a message's in ms
    std::snprintf(s, sizeof s, whole ? "%zu looks in %.1f s,%s with none of ours among its callers - it stood in"
                                     : "%zu looks in %.0f ms,%s with none of ours among its callers - it stood in",
                  looks_, whole ? seconds : seconds * 1000.0, share(lost_, looks_).c_str());
    std::string line = s;
    for (const auto& [image, n] : longest(stood_)) line += (line.back() == 'n' ? " " : ", ") + image + share(n, looks_);
    lines.push_back(line);
    const auto tell = [&](const char* head, const std::map<uint32_t, size_t>& of, bool asked) {
        line = head;
        size_t told = 0;
        for (const auto& [function, n] : longest(of)) {
            if (told++ == kFunctions) break;
            std::snprintf(s, sizeof s, " +0x%x%s", function, share(n, looks_).c_str());
            std::string one = s;
            if (asked) {
                std::map<std::string, size_t> where;
                for (auto a = asked_.lower_bound({function, ""}); a != asked_.end() && a->first.first == function; ++a)
                    where[a->first.second] = a->second;
                std::string in;
                for (const auto& [image, k] : longest(where)) in += (in.empty() ? "" : ", ") + image + share(k, looks_);
                if (!in.empty()) one += " (" + in + ")";
            }
            if (line.size() + one.size() > kLine) lines.push_back(line), line = head;
            line += one;
        }
        lines.push_back(line);
    };
    tell("our functions with all they call -", with_, false);
    tell("our functions, their own and what they ask of others -", own_, true);
    *this = Tally();
    return lines;
}

void Longest::add(uint32_t message, double nowMs, const std::vector<callers64::Caller>& calls,
                  const std::vector<stackscan::Module>& images, int ours) {
    if (message != message_) {
        over();
        message_ = message;
        now_.from = nowMs;
    }
    if (!message) return;
    now_.to = nowMs;
    now_.looks.add(calls, images, ours);
}

void Longest::over() {
    if (!most_.looks.looks() || now_.to - now_.from > most_.to - most_.from) std::swap(most_, now_);
    now_ = Message();
}

std::vector<std::string> Longest::report() {
    over();
    message_ = 0;
    Message told;
    std::swap(told, most_);
    return told.looks.report((told.to - told.from) / 1000.0);
}

}  // namespace uagfx::owntime
