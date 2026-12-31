#include "core/skill_plan.hpp"

#include <algorithm>
#include <sstream>

#include "core/skill_tree_view.hpp"
#include "core/skill_window.hpp"

namespace uagfx::skillplan {
namespace {

using skilltreeview::find;

skillwin::Skill* find(skillwin::Data& d, int id) {
    return const_cast<skillwin::Skill*>(find(static_cast<const skillwin::Data&>(d), id));
}

bool reqsPlanned(const skillwin::Data& d, const skillwin::Skill& k) {
    for (const auto& [need, lv] : k.req)
        if (planLevel(d, need) < lv) return false;
    return true;
}

}  // namespace

int extra(const skillwin::Skill& k) { return std::max(0, k.target - k.level); }

bool byPoints(const skillwin::Skill& k) {
    return k.lock != skillwin::Lock::Quest && k.lock != skillwin::Lock::Wedding && k.lock != skillwin::Lock::SoulLink;
}

int planLevel(const skillwin::Data& d, int id) {
    const skillwin::Skill* k = find(d, id);
    return k ? std::max(k->level, k->target) : 0;
}

int cost(const skillwin::Data& d) {
    int n = 0;
    for (const skillwin::Tab& t : d.tabs)
        for (const skillwin::Skill& k : t.skills) n += extra(k);
    return n;
}

int left(const skillwin::Data& d) { return d.points - cost(d); }

bool canPlan(const skillwin::Data& d, const skillwin::Skill& k) {
    const int now = std::max(k.level, k.target);
    return byPoints(k) && left(d) > 0 && (k.most <= 0 || now < k.most) && reqsPlanned(d, k);
}

bool up(skillwin::Data& d, int id) {
    skillwin::Skill* k = find(d, id);
    if (!k || !canPlan(d, *k)) return false;
    k->target = std::max(k->level, k->target) + 1;
    return true;
}

bool down(skillwin::Data& d, int id) {
    skillwin::Skill* k = find(d, id);
    if (!k || extra(*k) <= 0) return false;
    k->target = k->target - 1 > k->level ? k->target - 1 : 0;
    for (bool again = true; again;) {  // what needed it planned no more
        again = false;
        for (skillwin::Tab& t : d.tabs)
            for (skillwin::Skill& s : t.skills)
                if (extra(s) > 0 && !reqsPlanned(d, s)) {
                    s.target = 0;
                    again = true;
                }
    }
    return true;
}

int nextToApply(const skillwin::Data& d) {
    for (const skillwin::Tab& t : d.tabs)
        for (const skillwin::Skill& k : t.skills)
            if (extra(k) > 0 && skillwin::canRaise(k, d.points)) return k.id;
    return -1;
}

void put(skillwin::Data& d, const Targets& t) {
    for (skillwin::Tab& tab : d.tabs)
        for (skillwin::Skill& k : tab.skills) {
            const auto at = t.find(k.id);
            k.target = 0;
            if (at == t.end() || at->second <= k.level || !byPoints(k)) continue;
            k.target = k.most > 0 ? std::min(at->second, k.most) : at->second;
        }
}

Targets taken(const skillwin::Data& d) {
    Targets out;
    for (const skillwin::Tab& t : d.tabs)
        for (const skillwin::Skill& k : t.skills)
            if (extra(k) > 0) out[k.id] = k.target;
    return out;
}

std::string textOf(const Targets& t) {
    std::string out;
    for (const auto& [id, level] : t) out += std::to_string(id) + " " + std::to_string(level) + "\n";
    return out;
}

Targets targetsOf(const std::string& text) {
    Targets out;
    std::istringstream lines(text);
    for (int id = 0, level = 0; lines >> id >> level;)
        if (id > 0 && level > 0) out[id] = level;
    return out;
}

Applying::End Applying::turn(const skillwin::Data& d, uint32_t now, const std::function<void(int skill)>& ask) {
    constexpr uint32_t kAnswerMs = 1500;
    if (!on_) return End::None;
    if (asked_ >= 0 && skilltreeview::levelOf(d, asked_) <= level_) {  // not learned yet
        if (now - askedAt_ < kAnswerMs) return End::None;
        if (++tries_ > 1) return over(End::NoAnswer);
    } else {
        tries_ = 0;
    }
    const Targets still = taken(d);
    if (still.empty()) return over(End::Done);
    asked_ = nextToApply(d);
    skill_ = asked_ < 0 ? still.begin()->first : asked_;
    if (asked_ < 0) return over(End::NotYet);
    level_ = skilltreeview::levelOf(d, asked_), askedAt_ = now;
    ask(asked_);
    return End::None;
}

}  // namespace uagfx::skillplan
