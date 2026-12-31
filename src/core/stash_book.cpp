#include "core/stash_book.hpp"

#include <algorithm>
#include <sstream>

namespace uagfx::stashbook {
namespace {

const char* kKinds[] = {"bag", "cart", "storage", "guild"};
constexpr int kMostOfAnAccount = 1000;

std::string escaped(const std::string& s) {
    std::string out;
    for (const char c : s) out += c == ' ' ? std::string("%20") : c == '%' ? std::string("%25") : std::string(1, c);
    return out;
}

std::string unescaped(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s.compare(i, 3, "%20") == 0) {
            out += ' ';
            i += 2;
        } else if (s.compare(i, 3, "%25") == 0) {
            out += '%';
            i += 2;
        } else {
            out += s[i];
        }
    }
    return out;
}

// The same storage at two times: nine of ten kinds of things in both; a few things tell nothing
bool sameStorage(const std::map<int, int>& a, const std::map<int, int>& b) {
    constexpr size_t kTells = 20;
    if (std::min(a.size(), b.size()) < kTells) return false;
    size_t both = 0;
    for (const auto& [id, n] : a) both += b.count(id);
    return both * 10 >= std::max(a.size(), b.size()) * 9;
}

}  // namespace

std::optional<Kind> storageOf(int mostPlaces) {
    if (mostPlaces <= 0) return std::nullopt;
    return mostPlaces > kMostOfAnAccount ? Kind::Guild : Kind::Storage;
}

bool Book::note(const Place& p, const std::map<int, int>& counts) {
    if (p.owner.empty()) return false;
    bool changed = false;
    if (p.kind == Kind::Guild)
        for (auto it = places_.begin(); it != places_.end();) {
            const bool was = it->first.kind == Kind::Storage && sameStorage(it->second.counts, counts);
            it = was ? places_.erase(it) : std::next(it);
            changed = changed || was;
        }
    Kept& have = places_[p];
    if (have.counts == counts && have.who == p.who) return changed;
    have = {p.who, counts};
    return true;
}

std::string Book::text() const {
    std::string out;
    for (const auto& [p, kept] : places_) {
        out += std::string(kKinds[int(p.kind)]) + ' ' + escaped(p.owner) + ' ';
        bool first = true;
        for (const auto& [id, n] : kept.counts) {
            if (!first) out += ',';
            first = false;
            out += std::to_string(id) + ':' + std::to_string(n);
        }
        if (!kept.who.empty()) out += (kept.counts.empty() ? "- " : " ") + escaped(kept.who);
        out += '\n';
    }
    return out;
}

Book Book::parse(const std::string& text) {
    Book b;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream l(line);
        std::string kind, owner, list, who;
        if (!(l >> kind >> owner)) continue;
        l >> list >> who;
        Place p;
        const auto k = std::find_if(std::begin(kKinds), std::end(kKinds), [&](const char* x) { return kind == x; });
        if (k == std::end(kKinds)) continue;
        p.kind = Kind(k - std::begin(kKinds));
        p.owner = unescaped(owner);
        std::map<int, int> counts;
        std::istringstream items(list);
        std::string one;
        while (std::getline(items, one, ',')) {
            const size_t colon = one.find(':');
            if (colon == std::string::npos) continue;
            const int id = std::atoi(one.substr(0, colon).c_str()), n = std::atoi(one.substr(colon + 1).c_str());
            if (id > 0 && n > 0) counts[id] = n;
        }
        b.places_[p] = {unescaped(who), counts};
    }
    return b;
}

std::vector<std::pair<Place, int>> Book::find(const std::function<bool(int)>& wanted,
                                               const std::vector<Place>& here) const {
    std::vector<std::pair<Place, int>> out;
    for (const auto& [p, kept] : places_) {
        if (std::find(here.begin(), here.end(), p) != here.end()) continue;
        int sum = 0;
        for (const auto& [id, n] : kept.counts)
            if (wanted(id)) sum += n;
        if (sum > 0) out.emplace_back(Place{p.kind, p.owner, kept.who}, sum);
    }
    std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    return out;
}

namespace {

std::string nameOf(const Place& p, const Texts& t, const std::vector<Place>& own) {
    if (p.kind == Kind::Bag) return p.owner;
    if (p.kind == Kind::Cart) return p.owner + ", " + t.cart;
    const std::string& name = p.kind == Kind::Guild ? t.guild : t.storage;
    if (std::find(own.begin(), own.end(), p) != own.end()) return name;
    const std::string& who = p.who.empty() && p.kind == Kind::Storage ? t.other : p.who;
    return who.empty() ? name : name + " (" + who + ")";
}

}  // namespace

std::string line(const std::vector<std::pair<Place, int>>& found, const Texts& t, const std::vector<Place>& own,
                 size_t most) {
    if (found.empty()) return "";
    std::string list;
    for (size_t i = 0; i < found.size() && i < most; ++i)
        list += (list.empty() ? "" : " \xC2\xB7 ") + nameOf(found[i].first, t, own) + " \xC3\x97" +
                std::to_string(found[i].second);
    if (found.size() > most) list += " \xE2\x80\xA6";
    const size_t at = t.also.find("{1}");
    std::string out = t.also;
    if (at != std::string::npos) out.replace(at, 3, list);
    return out;
}

}  // namespace uagfx::stashbook
