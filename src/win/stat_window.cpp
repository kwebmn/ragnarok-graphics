#include "win/stat_window.hpp"

#include <algorithm>
#include <cstdio>
#include <map>
#include <string>

#include "core/char_status.hpp"
#include "core/hash64.hpp"
#include "core/layout.hpp"
#include "core/stat_math.hpp"
#include "core/stat_window.hpp"
#include "core/ui_style.hpp"
#include "pad/win/runtime.hpp"
#include "win/buff_overlay.hpp"
#include "win/equip_window.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/game_mode.hpp"
#include "win/game_wnd.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/picture_draw.hpp"
#include "win/placed_part.hpp"
#include "win/reference_load.hpp"
#include "uikit/stats_live.hpp"

namespace uagfx::win::statswin {
namespace {

namespace sw = uagfx::statwin;
namespace sl = uikit::stats;
using sw::Part;

// uaRO.exe's: its window (UI window 0xB) and that one's close button; the game mode's message 0x20 - a stat's point
// (13 STR .. 18 LUK, 1)
constexpr gamewnd::Known kStats{gamewnd::kManager + 0x80, 0x698700, 0x4722A0};
constexpr int kCloseButton = 0x87, kRaiseMsg = 0x20, kFirstStat = 13;
constexpr ULONGLONG kReadMs = 200;

constexpr PlacedWindow::Kept kKept{"stats", layout::kStatsState, {0.57f, 0.2f}, uistyle::readingScale};

// .297, .298: the plan buffs' skills as learned, from the session's skill list (win/skill_window's: a node's record
// at +8 - the skill +4, its level +12)
constexpr uint32_t kSkillList = 0x771148 + 0x2D8;
void readLearned(sw::Data& d) {
    for (int& l : d.learned) l = 0;
    const uint32_t head = read32(kSkillList);
    if (!head) return;
    uint32_t node = read32(head);
    for (int n = 0; node && node != head && n < 600; ++n, node = read32(node)) {
        int32_t r[4] = {};
        if (!readGame(node + 8, r, sizeof r)) break;
        for (int i = 0; i < sw::kPlanBuffs; ++i)
            if (sw::kPlanBuffSpecs[i].skill && r[1] == sw::kPlanBuffSpecs[i].skill)
                d.learned[i] = std::clamp(int(r[3]), 0, 10);
    }
}

// .296: the map's monsters, the most spawned first, no bosses (the site's pack, as «Довідник»)
void readMapMobs(sw::Data& d) {
    std::string map = readGameMap();
    const size_t dot = map.rfind('.');
    if (dot != std::string::npos) map.resize(dot);
    const auto index = reference::index();
    if (map == d.map && (!d.mapMobs.empty() || !index)) return;
    d.map = map;
    d.mapMobs.clear();
    if (!index) return;
    const auto hints = index->maps.find(map);
    if (hints == index->maps.end()) return;
    for (const auto& on : hints->second.mobs) {
        const auto m = index->mobs.find(on.id);
        if (m == index->mobs.end() || m->second.boss) continue;
        d.mapMobs.push_back(sw::MapMob{on.id, m->second.lv, m->second.hp, m->second.name});
        if (int(d.mapMobs.size()) >= sw::kMobRows * 2) break;  // some may be none of the server's
    }
}

// 3.0.11-beta.264 (the «Характеристики» concept, stage 1): the server's numbers against core/stat_math's from the
// stats alone - told the log once a change (20 at most): with nothing worn and no buffs they must be the same; a
// difference elsewhere is the things' and the buffs' (or a formula of ours to look at)
constexpr uint32_t kJobAt = 0x771F8C;
void serverCheck(const charstatus::Status& st, int weapon, int other) {
    namespace sm = uagfx::statmath;
    static std::string told;
    static int times = 0;
    const int job = int(read32(kJobAt)), lv = st.baseLevel;
    if (lv <= 0 || times >= 20) return;
    int t[sm::kStats];
    for (int i = 0; i < sm::kStats; ++i) t[i] = st.statBase[i] + st.statBonus[i];
    std::string aspdWeapons;  // the job's weapons that give the server's ASPD with these stats
    for (int w = 0; w < sm::kWeapons; ++w) {
        const int a = sm::amotion(job, w, t[sm::Agi], t[sm::Dex]);
        if (a > 0 && sm::aspd10(a) / 10 == st.aspd) aspdWeapons += (aspdWeapons.empty() ? "" : ",") + std::to_string(w);
    }
    char line[512];
    std::snprintf(line, sizeof line,
                  "job %d lv %d/%d: ATK %d (ours %d melee, %d ranged, the weapon's the rest), MATK %d~%d (%d~%d), "
                  "HIT %d (%d), FLEE %d (%d), "
                  "CRIT %d (%d.%d), MDEF+%d (%d), HP %d (%d), SP %d (%d), weight %d (%d), ASPD %d (weapons %s; worn "
                  "%d+%d)",
                  job, lv, st.jobLevel, st.atk, sm::atk(t, 0), sm::atk(t, 11), st.matkMin, st.matkMax,
                  sm::matkMin(t[sm::Int]), sm::matkMax(t[sm::Int]), st.hit, sm::hit(lv, t[sm::Dex]), st.flee,
                  sm::flee(lv, t[sm::Agi]), st.crit, sm::crit10(t[sm::Luk]) / 10, sm::crit10(t[sm::Luk]) % 10, st.mdef2,
                  sm::softMdef(t[sm::Int], t[sm::Vit]), st.hpMost, sm::maxHp(job, lv, t[sm::Vit]), st.spMost,
                  sm::maxSp(job, lv, t[sm::Int]), st.weightMost, sm::weightMost(job, st.statBase[sm::Str]), st.aspd,
                  aspdWeapons.empty() ? "none" : aspdWeapons.c_str(), weapon, other);
    if (line == told) return;
    told = line;
    ++times;
    LOG_INFO("stats: the server's against the formulas - %s", line);
}

void readData(sw::Data& d) {
    charstatus::Status st;
    if (!readOwnStatus(st)) return;
    std::copy(st.statBase, st.statBase + sw::kStats, d.base);
    std::copy(st.statBonus, st.statBonus + sw::kStats, d.bonus);
    std::copy(st.statNeed, st.statNeed + sw::kStats, d.need);
    d.free = st.statusPoints;
    d.atk = st.atk, d.atk2 = st.atk2;
    d.matkMin = st.matkMin, d.matkMax = st.matkMax;
    d.hit = st.hit, d.crit = st.crit;
    d.def = st.def, d.def2 = st.def2;
    d.mdef = st.mdef, d.mdef2 = st.mdef2;
    d.flee = st.flee, d.flee2 = st.flee2;
    d.aspd = st.aspd;
    d.job = int(read32(kJobAt));  // 3.0.11-beta.266: the panel «Як рахується»'s
    d.baseLevel = st.baseLevel, d.jobLevel = st.jobLevel;
    d.hpMost = st.hpMost, d.spMost = st.spMost;
    d.weight = st.weight, d.weightMost = st.weightMost;
    readMapMobs(d);
    readLearned(d);
    const sw::Hands hands = equipwin::handsNow();  // 3.0.27-beta.84: the worn weapon, not one its ASPD fits
    d.weapon = hands.weapon, d.other = hands.other;
    for (int i = 0; i < sw::kPlanBuffs; ++i) d.buffNow[i] = buffoverlay::timers().on(sw::kPlanBuffSpecs[i].icon);
    serverCheck(st, d.weapon, d.other);
}

struct Stats final : PlacedPart<sl::Model, sw::Layout, sl::rml, sl::bind, sl::refit> {
    Stats() : PlacedPart(winstack::Win::Stats, kKept) {}

    gamewnd::Behind game{kStats, "stats: the game's «Характеристики» window"};
    sw::Data data;
    uint64_t dataKey = 0;
    ULONGLONG readAt = 0;
    sw::Show show;
    int tab = 0, refJob = -1;  // 3.0.11-beta.267: the tab shown, the class «Довідка» tells of (-1 the character's)
    int padRow = 0;            // .296: «Планування»'s row in the controller's frame (core/stat_window planPartOf)
    // .296: the plans kept by character (uaro-graphics\stat-plans.txt), whose this one is; what was written last
    std::map<std::string, sw::SavedPlan> plans;
    bool plansRead = false;
    std::string owner;
    uint64_t keptPlan = 0;
    uint64_t planFor = 0;  // .268: the stats, the level and the free points the plan was last made from; 0 none

    void frame(HWND wnd, bool now, double pixels, int w, int h) {
        turn(now, "stats: [interface] status");
        const uint32_t window = game.hold(on);
        if (!open(on && window, wnd, pixels, w, h)) return hide();
        const ULONGLONG t = GetTickCount64();
        if (fresh || t - readAt >= kReadMs) {
            readAt = t;
            readData(data);
            dataKey = sw::keyOf(data);
        }
        plan();
        lay(Key64().all(dataKey, tab, refJob).value(), [this] {
            return sw::layout(0, 0, scale, data, sw::textsIn(language()), measure, tab, refJob);
        });
        float x = 0, y = 0;
        sw::Hit lit = pointed(x, y) ? sw::hitTest(layout, x, y) : sw::Hit{};
        if (uapad::runtime::navLook().shown) {  // 3.0.11-beta.92, .296: the controller's stat or row instead
            if (tab == 0) lit = {Part::Plus, show.selected = std::max(show.selected, 0)};
            if (tab == sw::kPlanTab) lit = sw::planPartOf(padRow);
        }
        sw::point(show, lit);
        sw::follow(data, show);
        give(Key64().all(dataKey, sw::keyOf(show), tab, refJob).value(), [this](sl::Model& m) {
            sl::fill(m, made, data, show, sw::textsIn(language()), measure);
        });
    }

    // The plan: a character's kept one taken once its name is known; begun from the character as it is, and gone on
    // with after a level or a point spent; written when it changed
    void plan() {
        const std::string path = layout::join(gameDir(), layout::kStatPlans);
        if (!plansRead) {
            plansRead = true;
            std::string text;
            if (readTextFile(path, text)) plans = sw::parsePlans(text);
        }
        const auto key = [this] {
            return Key64().all(show.plan.base, show.plan.level, show.plan.buffs, show.aspdGoal).value();
        };
        if (const std::string own = readOwnName(); !own.empty() && own != owner && data.baseLevel > 0) {
            owner = own;
            const auto kept = plans.find(own);
            const sw::SavedPlan was = kept == plans.end() ? sw::SavedPlan{} : kept->second;
            show.plan = was.plan, show.aspdGoal = was.aspdGoal;
            keptPlan = key();
            planFor = 0;
            if (kept != plans.end() && tell()) LOG_INFO("stats: the kept plan taken (level %d)", was.plan.level);
        }
        const uint64_t from = Key64().all(data.base, data.baseLevel, data.free).value();
        if (show.plan.level < data.baseLevel || planFor != from) {
            show.plan = sw::planAfter(data, show.plan);
            planFor = from;
        }
        if (owner.empty() || key() == keptPlan) return;
        keptPlan = key();
        plans[owner] = sw::SavedPlan{show.plan, show.aspdGoal};
        if (!writeFileAtomic(path, sw::plansText(plans)) && tell())
            LOG_INFO("stats: %s cannot be written", path.c_str());
    }

    void raise(int stat, const char* how) {
        show.selected = stat;
        if (!sw::canRaise(data, stat)) return;
        const bool sent = gamemode::tell(kRaiseMsg, kFirstStat + stat, 1);
        readAt = 0;
        if (tell()) LOG_INFO("stats: %s +1 by %s %s", sw::kNames[stat], how, sent ? "asked" : "not asked");
    }

    void close() { gamewnd::press(kStats.now(), kCloseButton); }

    bool mouse(HWND wnd, UINT m, LPARAM lp, LRESULT& result) {
        float x = 0, y = 0;
        if (!at(wnd, m, lp, x, y)) return false;
        if (dragged(m, x, y)) return result = 0, true;
        const sw::Hit hit = sw::hitTest(layout, x - float(layout.x), y - float(layout.y));
        if (hit.part == Part::None || m == WM_MOUSEMOVE) return false;
        if (m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) press(hit, x, y);
        return result = 0, true;
    }

    void press(const sw::Hit& hit, float x, float y) {
        if (const int row = sw::planRowOf(hit.part, hit.index); row >= 0) {
            const bool more = hit.part == Part::PlanPlus || (hit.part != Part::PlanMinus && hit.index > 0);
            const int step = hit.part != Part::Goal && GetKeyState(VK_SHIFT) < 0 ? 10 : 1;
            return sw::planStep(data, show, row, more ? step : -step);
        }
        switch (hit.part) {
            case Part::Close:
                if (tell()) LOG_INFO("stats: its close - the game's own window asked to close (its 0x87)");
                close();
                break;
            case Part::Plus: raise(hit.index, "its «+»"); break;
            case Part::Row:
                show.selected = hit.index;
                show.pinnedBattle = -1;
                break;
            case Part::Battle:  // 3.0.11-beta.266: a battle row's formulas kept in the panel (again: let go)
                show.pinnedBattle = show.pinnedBattle == hit.index ? -1 : hit.index;
                break;
            case Part::Tab:
                tab = hit.index;
                if (tell()) LOG_INFO("stats: the tab %d", tab);
                break;
            case Part::PlanReset: show.plan = sw::planFrom(data); break;
            case Part::Arrow: refJob = sw::classBeside(made.refJob, hit.index ? 1 : -1); break;
            case Part::Title: grab(x, y); break;
            default: break;
        }
    }

    void pad(PadCommand c) {
        const bool sides = c == PadCommand::Left || c == PadCommand::Right;
        const bool rows = c == PadCommand::Up || c == PadCommand::Down;
        const int by = c == PadCommand::Right || c == PadCommand::Down || c == PadCommand::TabOn ? 1 : -1;
        if (c == PadCommand::Close) return close();
        if (c == PadCommand::TabBack || c == PadCommand::TabOn) {
            tab = (tab + by + sw::kTabs) % sw::kTabs;
        } else if (tab == sw::kPlanTab) {
            if (rows) padRow = sw::planRowBeside(data, padRow, by);
            if (sides) sw::planStep(data, show, padRow, by);
            if (c == PadCommand::Reset) show.plan = sw::planFrom(data);
        } else if (tab == sw::kRefTab) {
            if (sides) refJob = sw::classBeside(made.refJob, by);
        } else {
            const int stat = std::max(show.selected, 0);
            if (rows) show.selected = (stat + by + sw::kStats) % sw::kStats;
            if (c == PadCommand::Raise) raise(stat, "the controller's A");
        }
    }
};

Stats& state() {
    static Stats s;
    return s;
}

}  // namespace

PlacedWindow& window() { return state(); }

void frame(HWND game, bool on, double k, int targetWidth, int targetHeight) {
    state().frame(game, on, k, targetWidth, targetHeight);
}

bool mouse(HWND game, UINT m, WPARAM, LPARAM lp, LRESULT& result) { return state().mouse(game, m, lp, result); }

void padCommand(PadCommand c) {
    if (state().shown) state().pad(c);
}

void beforeGameDraw() {
    if (state().on) state().game.hold(true);
}

}  // namespace uagfx::win::statswin
