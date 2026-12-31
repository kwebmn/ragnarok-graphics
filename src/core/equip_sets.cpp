#include "core/equip_sets.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <sstream>

namespace uagfx::equipsets {
namespace ew = uagfx::equipwin;
namespace {

template <class A, class B>
bool same(const A& a, const B& b) {
    return a.id == b.id && a.refine == b.refine;
}
template <class A, class B>
bool alike(const A& a, const B& b) {
    return same(a, b) && std::equal(std::begin(a.cards), std::end(a.cards), std::begin(b.cards));
}

int otherHand(int slot) { return slot == ew::AccL ? int(ew::AccR) : slot == ew::AccR ? int(ew::AccL) : -1; }

// Where each thing of a set is
struct Found {
    int slot = -1;   // worn there now, or to be put there
    bool worn = false;
    int owned = -1;  // the bag's that serves, -1 none
};
struct Match {
    std::vector<Found> things;
    std::array<bool, ew::kSlots> extra{};  // worn there now, not of the set
};

Match matchOf(const Set& set, const std::vector<Owned>& bag, const ew::Worn now[ew::kSlots]) {
    Match m;
    m.things.resize(set.things.size());
    std::array<bool, ew::kSlots> taken{};  // a thing of the set is worn there, or goes there
    const auto put = [&](size_t i, int slot, bool worn) {
        m.things[i].slot = slot, m.things[i].worn = worn;
        taken[size_t(slot)] = true;
    };
    const auto each = [&](const auto& tell) {
        for (size_t i = 0; i < set.things.size(); ++i)
            if (m.things[i].slot < 0) tell(i, set.things[i]);
    };
    const auto wornAt = [&](const Thing& t, int slot) {
        return slot >= 0 && !taken[size_t(slot)] && now[slot].index > 0 && alike(now[slot], t);
    };
    each([&](size_t i, const Thing& t) { if (wornAt(t, t.slot)) put(i, t.slot, true); });
    each([&](size_t i, const Thing& t) { if (wornAt(t, otherHand(t.slot))) put(i, otherHand(t.slot), true); });
    each([&](size_t i, const Thing& t) {  // to its own place, unless a thing of the set sits there
        put(i, taken[size_t(t.slot)] && otherHand(t.slot) >= 0 ? otherHand(t.slot) : t.slot, false);
    });
    std::vector<bool> used(bag.size(), false);
    for (const bool exact : {true, false})  // the same cards for all of them first
        for (size_t i = 0; i < set.things.size(); ++i) {
            const Thing& t = set.things[i];
            if (m.things[i].worn || m.things[i].owned >= 0) continue;
            for (size_t b = 0; b < bag.size(); ++b) {
                if (used[b] || bag[b].worn || !bag[b].identified) continue;
                if (exact ? !alike(bag[b], t) : !same(bag[b], t)) continue;
                used[b] = true;
                m.things[i].owned = int(b);
                break;
            }
        }
    for (int slot = 0; slot < ew::kSlots; ++slot)  // shown there first: a two-hander's other place is not a thing
        m.extra[size_t(slot)] = now[slot].index > 0 && !now[slot].spill && !taken[size_t(slot)];
    return m;
}

}  // namespace

std::string Set::text() const {
    std::string out;
    char line[96];
    for (const Thing& t : things) {
        std::snprintf(line, sizeof line, "%d %d %d %d %d %d %d\n", t.slot, t.id, t.refine, t.cards[0], t.cards[1],
                      t.cards[2], t.cards[3]);
        out += line;
    }
    return out;
}

Set Set::parse(const std::string& text) {
    Set s;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        Thing t;
        std::istringstream l(line);
        if (!(l >> t.slot >> t.id >> t.refine >> t.cards[0] >> t.cards[1] >> t.cards[2] >> t.cards[3])) continue;
        if (t.slot < 0 || t.slot >= ew::kSlots || t.id <= 0) continue;
        s.things.push_back(t);
    }
    return s;
}

std::string textOf(const Sets& sets) {
    std::string out;
    for (size_t i = 0; i < sets.size(); ++i) out += '#' + std::to_string(i + 1) + '\n' + sets[i].text();
    return out;
}

Sets setsOf(const std::string& text) {
    std::array<std::string, kSets> lines;
    std::istringstream in(text);
    std::string line;
    int set = -1;  // the lines of no set, or of a number there is none of, passed over
    while (std::getline(in, line)) {
        if (!line.empty() && line[0] == '#') {
            const int n = std::atoi(line.c_str() + 1);
            set = n >= 1 && n <= kSets ? n - 1 : -1;
        } else if (set >= 0) {
            lines[size_t(set)] += line + '\n';
        }
    }
    Sets sets;
    for (size_t i = 0; i < sets.size(); ++i) sets[i] = Set::parse(lines[i]);
    return sets;
}

Set capture(const ew::Worn now[ew::kSlots]) {
    Set s;
    for (int i = 0; i < ew::kSlots; ++i) {
        const ew::Worn& w = now[i];
        if (w.index <= 0 || w.spill || w.id <= 0) continue;  // a two-handed weapon once, at the weapon's slot
        Thing t;
        t.slot = i, t.id = w.id, t.refine = w.refine;
        std::copy(std::begin(w.cards), std::end(w.cards), t.cards);
        s.things.push_back(t);
    }
    return s;
}

std::vector<Step> plan(const Set& set, const std::vector<Owned>& bag, const ew::Worn now[ew::kSlots]) {
    if (set.things.empty()) return {};  // nothing kept in it - not «everything off»
    const Match m = matchOf(set, bag, now);
    std::vector<Step> out;
    for (int slot = 0; slot < ew::kSlots; ++slot)  // what the set has not taken off first
        if (m.extra[size_t(slot)]) out.push_back(Step{now[slot].index, ew::kBits[slot], slot, true});
    for (const Found& f : m.things)
        if (f.owned >= 0) out.push_back(Step{bag[size_t(f.owned)].index, ew::kBits[f.slot], f.slot, false});
    return out;
}

bool wornNow(const Set& set, const ew::Worn now[ew::kSlots]) {
    if (set.things.empty()) return false;
    const Match m = matchOf(set, {}, now);
    return std::all_of(m.things.begin(), m.things.end(), [](const Found& f) { return f.worn; }) &&
           std::none_of(m.extra.begin(), m.extra.end(), [](bool e) { return e; });
}

std::vector<Thing> missing(const Set& set, const std::vector<Owned>& bag, const ew::Worn now[ew::kSlots]) {
    const Match m = matchOf(set, bag, now);
    std::vector<Thing> out;
    for (size_t i = 0; i < m.things.size(); ++i)
        if (!m.things[i].worn && m.things[i].owned < 0) out.push_back(set.things[i]);
    return out;
}

}  // namespace uagfx::equipsets
