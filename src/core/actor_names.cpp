#include "core/actor_names.hpp"

namespace uagfx::actornames {

Kind kindOf(int cls, const Entry* e) {
    if (!e || e->name.empty()) return Kind::None;
    if (cls == 45) return Kind::None;  // a warp
    if (cls < 45 || (cls >= 4000 && cls < 6000)) return Kind::Player;
    if (cls >= 46 && cls <= 999) return Kind::Npc;
    if (cls >= 1001 && cls <= 3999) return e->info ? Kind::Monster : Kind::Pet;
    if (cls >= 6001 && cls <= 6052) return Kind::Pet;
    return Kind::None;
}

std::string shown(const std::string& name) {
    std::string s = name.substr(0, name.find('#'));
    const size_t from = s.find_first_not_of(' ');
    if (from == std::string::npos) return "";
    return s.substr(from, s.find_last_not_of(' ') - from + 1);
}

std::string monsterLine(const std::string& name, int lv, int hp) {
    std::string out = name;
    if (lv > 0) out += " \xC2\xB7 Lv " + std::to_string(lv);
    if (hp >= 0) out += " \xC2\xB7 " + std::to_string(hp) + "%";
    return out;
}

bool Switches::on(Kind k) const {
    switch (k) {
        case Kind::Monster: return monsters;
        case Kind::Npc: return npcs;
        case Kind::Player: return players;
        case Kind::Pet: return pets;
        case Kind::None: break;
    }
    return false;
}

void Book::heard(uint32_t id, const std::string& name, bool info, int hp, int lv) {
    Entry& e = names_[id];
    if (!name.empty()) e.name = name;
    if (info) {
        e.info = true;
        e.hp = hp;
        if (lv > 0) e.lv = lv;
    }
    asked_.erase(id);
}

const Entry* Book::find(uint32_t id) const {
    const auto it = names_.find(id);
    return it == names_.end() ? nullptr : &it->second;
}

std::vector<uint32_t> Book::due(const std::vector<uint32_t>& ids, uint64_t nowMs, size_t most) {
    std::vector<uint32_t> out;
    for (const uint32_t id : ids) {
        if (out.size() >= most) break;
        if (names_.count(id)) continue;
        const auto at = asked_.find(id);
        if (at != asked_.end() && nowMs - at->second <= kAskAgainMs) continue;
        asked_[id] = nowMs;
        out.push_back(id);
    }
    return out;
}

void Book::clear() {
    names_.clear();
    asked_.clear();
}

}  // namespace uagfx::actornames
