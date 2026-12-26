#include "core/thread_looks.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <utility>

namespace uagfx::threadlooks {
namespace {

const std::string& nameOf(const Call& c) { return c.function.empty() ? c.module : c.function; }

std::string most(const std::map<std::string, uint64_t>& of, uint64_t all, size_t count) {
    std::vector<std::pair<std::string, uint64_t>> v(of.begin(), of.end());
    std::stable_sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    std::string out;
    for (size_t k = 0; k < v.size() && k < count; ++k) {
        char share[16];
        std::snprintf(share, sizeof share, " %.0f%%", 100.0 * double(v[k].second) / double(std::max<uint64_t>(all, 1)));
        out += (out.empty() ? "" : ", ") + v[k].first + share;
    }
    return out;
}

}  // namespace

bool maker(const std::string& module) {
    std::string m = module;
    for (char& c : m) c = char(std::tolower(static_cast<unsigned char>(c)));
    for (const char* first : {"sl.", "nv", "_nv", "uaro"})
        if (m.rfind(first, 0) == 0) return true;
    return false;
}

std::string asked(const std::vector<Call>& calls) {
    if (calls.empty()) return "?";
    size_t at = 0;
    while (at < calls.size() && !maker(calls[at].module)) ++at;
    if (at == calls.size()) return nameOf(calls[0]);
    std::string out = at ? nameOf(calls[at - 1]) + " from " + calls[at].module : calls[at].module;
    for (size_t k = at + 1; k < calls.size(); ++k)  // and who that one works for
        if (maker(calls[k].module) && calls[k].module != calls[at].module) return out + " < " + calls[k].module;
    return out;
}

void Tally::add(const std::vector<Call>& calls, uint64_t ms) {
    ++looks_;
    ms_ += ms;
    asked_[asked(calls)] += ms;
    if (!calls.empty()) stood_[nameOf(calls[0])] += ms;
}

std::string Tally::askedMost(size_t count) const { return most(asked_, ms_, count); }
std::string Tally::stoodMost(size_t count) const { return most(stood_, ms_, count); }

void Silences::begin(uint64_t ms) {
    spoke_ = false;
    last_ = {ms, std::string()};
    silences_.clear();
}

void Silences::said(uint64_t ms, const std::string& word) {
    if (ms >= last_.ms + kLeastMs) silences_.push_back({ms - last_.ms, last_.after});
    size_t n = std::min(word.size(), kWord);
    while (n && n < word.size() && (static_cast<unsigned char>(word[n]) & 0xC0) == 0x80) --n;  // UTF-8: whole letters
    last_ = {ms, "\"" + word.substr(0, n) + (n < word.size() ? "...\"" : "\"")};
    spoke_ = true;
}

std::string Silences::longest(uint64_t now, size_t most) const {
    if (!spoke_) return {};
    std::vector<Silence> all = silences_;
    if (now >= last_.ms + kLeastMs) all.push_back({now - last_.ms, last_.after});
    std::stable_sort(all.begin(), all.end(), [](const Silence& a, const Silence& b) { return a.ms > b.ms; });
    std::string out;
    for (size_t k = 0; k < all.size() && k < most; ++k) {
        char took[32];
        std::snprintf(took, sizeof took, "%.1f s ", double(all[k].ms) / 1000.0);
        out += (out.empty() ? "" : ", ") + std::string(took) +
               (all[k].after.empty() ? "before its first word" : "after " + all[k].after);
    }
    return out;
}

std::string withoutStamps(const std::string& line) {
    size_t to = line.size(), from = 0;
    while (to && (line[to - 1] == '\n' || line[to - 1] == '\r')) --to;
    while (from < to && line[from] == '[') {
        const size_t end = line.find(']', from);
        if (end == std::string::npos) break;
        from = end + 1;
    }
    return line.substr(from, to - from);
}

}  // namespace uagfx::threadlooks
