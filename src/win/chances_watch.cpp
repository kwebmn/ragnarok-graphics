#include "win/chances_watch.hpp"

#include <windows.h>

#include <algorithm>
#include <vector>

#include "core/chances.hpp"
#include "core/char_status.hpp"
#include "core/reference_index.hpp"
#include "core/settings/strings.hpp"
#include "core/stat_math.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/log.hpp"
#include "win/real_ddraw.hpp"
#include "win/reference_load.hpp"
#include "win/words.hpp"

namespace uagfx::win::chancewatch {

namespace {

constexpr uint32_t kJobAt = 0x771F8C;                // the character's class (as win/stat_window)
constexpr uint32_t kSkillList = 0x771148 + 0x2D8;    // the session's skills (win/skill_window): +8 its record
constexpr int kLearningPotion = 227, kPharmacy = 228;  // AM_LEARNINGPOTION, AM_PHARMACY

struct Me {
    charstatus::Status st;
    bool known = false;
    int learning = 0, pharmacy = 0, job = 0;
};

struct State {
    bool refine = false, taming = false, pharmacy = false;
    Me me;
    ULONGLONG readAt = 0;
    std::vector<int> making;  // the last making list's things, in order
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

int full(const charstatus::Status& st, int i) { return st.statBase[i] + st.statBonus[i]; }

// the character's numbers, read again after half a second
const Me& me() {
    State& s = state();
    const ULONGLONG now = GetTickCount64();
    if (s.readAt && now - s.readAt < 500) return s.me;
    s.readAt = now;
    Me m;
    m.known = readOwnStatus(m.st) && m.st.baseLevel > 0;
    m.job = int(read32(kJobAt));
    if (s.pharmacy) {
        const uint32_t head = read32(kSkillList);
        uint32_t node = head ? read32(head) : 0;
        for (int n = 0; node && node != head && n < 600; ++n, node = read32(node)) {
            int32_t r[4] = {};
            if (!readGame(node + 8, r, sizeof r)) break;
            if (r[1] == kLearningPotion) m.learning = std::clamp(int(r[3]), 0, 10);
            if (r[1] == kPharmacy) m.pharmacy = std::clamp(int(r[3]), 0, 10);
        }
    }
    s.me = m;
    return s.me;
}

chances::RefineTexts refineTexts(bool risk) {
    chances::RefineTexts t;
    t.to = say(settings::Text::ChanceRefineTo);
    t.breaks = risk ? say(settings::Text::ChanceRefineBreaks) : std::string();
    t.top = say(settings::Text::ChanceRefineTop);
    return t;
}

std::string refineWords(int item, int refine, bool identified, bool risk) {
    const State& s = state();
    if (!s.refine || !identified || refine < 0 || refine > 99) return {};
    const int kind = chances::gearKind(item);
    if (kind < 0) return {};
    const Me& m = me();
    if (!m.known) return {};
    chances::RefineTexts t = refineTexts(risk);
    if (!risk) t.to = say(settings::Text::ChanceRefineShort);
    return chances::refineLine(kind, refine, full(m.st, 4), full(m.st, 5), t);
}

}  // namespace

void setOn(bool refine, bool taming, bool pharmacy) {
    State& s = state();
    if (s.pharmacy != pharmacy) s.readAt = 0;  // its skills read at once
    s.refine = refine;
    s.taming = taming;
    s.pharmacy = pharmacy;
}

void packet(const packets::Event& e) {
    if (const auto* l = std::get_if<packets::ProduceList>(&e)) {
        State& s = state();
        s.making = l->items;
        if (s.told < 20 && s.pharmacy) {
            ++s.told;
            LOG_INFO("chances: a making list of %d things", int(l->items.size()));
        }
    }
}

std::string refineTip(int item, int refine, bool identified) { return refineWords(item, refine, identified, true); }

std::string refineShort(int item, int refine, bool identified) {
    return refineWords(item, refine, identified, false);
}

int taming(int mob, int hpPercent) {
    if (!state().taming) return -1;
    const int capture = chances::captureOf(mob);
    if (capture <= 0) return -1;
    const auto ix = reference::index();
    if (!ix) return -1;
    const auto m = ix->mobs.find(mob);
    const Me& my = me();
    if (m == ix->mobs.end() || !my.known) return -1;
    return chances::taming(capture, my.st.baseLevel, full(my.st, 5), m->second.lv, hpPercent < 0 ? 100 : hpPercent);
}

std::string pharmacyRow(size_t row, size_t rows) {
    const State& s = state();
    if (!s.pharmacy || rows != s.making.size() || row >= rows) return {};
    const int item = s.making[row];
    const auto ix = reference::index();
    if (!ix) return {};
    const auto c = ix->craftOf.find(item);
    if (c == ix->craftOf.end()) return {};
    const bool potion = std::any_of(c->second.begin(), c->second.end(), [&](int at) {
        return at >= 0 && size_t(at) < ix->craft.size() && ix->craft[size_t(at)].skill == kPharmacy;
    });
    const Me& m = me();
    if (!potion || !m.known) return {};
    chances::Maker k;
    k.learning = m.learning;
    k.pharmacy = m.pharmacy;
    k.jobLevel = m.st.jobLevel;
    k.intel = full(m.st, 3);
    k.dex = full(m.st, 4);
    k.luk = full(m.st, 5);
    k.baby = statmath::baby(m.job);
    return settings::fmt(say(settings::Text::PickChance), {chances::percent(chances::pharmacy(item, k))});
}

}  // namespace uagfx::win::chancewatch
