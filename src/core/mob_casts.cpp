#include "core/mob_casts.hpp"

#include <cctype>
#include <cstring>

namespace uagfx::mobcasts {
namespace {

struct Named {
    const char* aegis;
    const char* words;
};
constexpr Named kMonsterSkills[] = {
#include "core/monster_skill_names.inc"
};

const char* serverWords(const std::string& aegis) {
    for (const Named& n : kMonsterSkills)
        if (aegis == n.aegis) return n.words;
    return nullptr;
}

// "NPC_SOMETHINGNEW" -> "Somethingnew", "XX_TWO_WORDS" -> "Two Words": the class's prefix off, each word capitalised
std::string readable(const std::string& aegis) {
    const size_t cut = aegis.find('_');
    const std::string rest = cut == std::string::npos ? aegis : aegis.substr(cut + 1);
    std::string out;
    bool first = true;
    for (char ch : rest) {
        if (ch == '_') {
            if (!out.empty() && out.back() != ' ') out += ' ';
            first = true;
            continue;
        }
        const unsigned char u = static_cast<unsigned char>(ch);
        out += first ? char(std::toupper(u)) : char(std::tolower(u));
        first = false;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

}  // namespace

void Casts::begin(uint32_t id, uint16_t skill, uint32_t nowMs) {
    if (!id || !skill) return;
    byId_[id] = Cast{skill, nowMs};
}

uint16_t Casts::skillOf(uint32_t id) const {
    const auto it = byId_.find(id);
    return it == byId_.end() ? 0 : it->second.skill;
}

void Casts::forget(uint32_t id) { byId_.erase(id); }

void Casts::prune(uint32_t nowMs) {
    for (auto it = byId_.begin(); it != byId_.end();) {
        if (nowMs - it->second.at > kKeepMs)
            it = byId_.erase(it);
        else
            ++it;
    }
}

bool monster(int cls) { return cls >= 1001 && cls <= 3999; }

std::string nameOf(const std::string& words, const std::string& aegis) {
    if (!words.empty() && words != aegis) return words;
    if (aegis.empty()) return words;
    if (const char* w = serverWords(aegis)) return w;
    return readable(aegis);
}

}  // namespace uagfx::mobcasts
