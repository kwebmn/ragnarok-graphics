#include "win/head_bars.hpp"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include "core/char_status.hpp"
#include "core/game_camera.hpp"
#include "core/hp_bar.hpp"
#include "core/mob_hp.hpp"
#include "core/own_ground.hpp"
#include "core/ui_style.hpp"
#include "win/far_bars.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/log.hpp"
#include "win/party_panel.hpp"
#include "win/ui_sheet.hpp"
#include "win/view3d.hpp"

namespace uagfx::win::headbarswin {
namespace {

constexpr uint32_t kOwnAccount = 0x771F7C;  // the character's own id (as mob_hp and smart_cast read it)

struct Shown {
    headbars::Bars bars;
    bool self = false;
    uint32_t id = 0;
    headbars::Vitals vitals;
};

struct State {
    headbars::Switches on;
    HpBars look = HpBars::Game;
    hpbar::Motions motions;
    std::vector<hpbar::Piece> pieces;  // the bars in the look of [interface] hp_bars; the game's: none
    bool wasOn = false;
    uisheet::Sheet sheet;
    int gen = 0;
    size_t lastKey = 0;
    std::vector<Shown> shown;
    float kk = 1, scale = 1, targetW = 0, targetH = 0;
    std::unordered_map<uint32_t, std::array<float, 4>> boxes;
    std::vector<ActorAt> actors;
    std::unordered_map<uint32_t, mobhp::Tall> talls;
    std::string map;
    bool ownOurs = false;
    std::unordered_set<uint32_t> partyOurs;  // the members whose bars are ours (their game's ones held)
    int shownTold = 0, heldTold = 0, noneTold = 0;
};

State& state() {
    static State s;
    return s;
}

// ... in the look of [interface] hp_bars (3.0.29-beta.62): at the plain one's width, its foot where that one's is;
// 3.0.29-beta.67: its strips no thinner than that one's
hpbar::Bar barIn(State& s, const Shown& one, uint64_t ms) {
    const headbars::Bars& b = one.bars;
    hpbar::Bar bar;
    bar.unit = b.hp.w / 60 * s.kk;
    bar.middle = (b.frame.x + b.frame.w / 2) * s.kk;
    bar.tall = b.hp.h * s.kk;
    bar.top = hpbar::topOver(s.look, (b.frame.y + b.frame.h) * s.kk, bar.unit, one.self, bar.tall);
    bar.hp = s.motions.step(one.id, one.vitals.hp, one.vitals.hpMost, ms).now(ms);
    if (one.self) bar.sp = hpbar::share(one.vitals.sp, one.vitals.spMost);
    bar.low = hpbar::low(one.vitals.hp, one.vitals.hpMost);
    bar.ticks = s.on.ticks;
    return bar;
}

void fill(State& s, uisheet::Content& c) {
    c.w = s.targetW, c.h = s.targetH;
    const float kk = s.kk;
    const auto box = [kk](const headbars::Box& b) { return panel::Box{b.x * kk, b.y * kk, b.w * kk, b.h * kk}; };
    for (const hpbar::Piece& p : s.pieces)
        c.fills.push_back(
            uikit::Fill{float(p.x), float(p.y), float(p.w), float(p.h), p.top, p.bottom, p.top != p.bottom});
    for (const Shown& one : s.shown) {
        const headbars::Bars& b = one.bars;
        float up = 0;  // the numbers stand over the bar as it is drawn
        if (s.look == HpBars::Game) {
            c.fill(box(b.frame), 0x000000, 0.72f);  // 3.0.27-beta.57: one element for them all (uikit/fills)
            c.fill(box(b.hpFill), b.hpRgb, 1);
            if (b.sp.w > 0) c.fill(box(b.spFill), headbars::kBlue, 1);
            const float tw = std::max(1.0f, kk * 0.75f);
            const float top = b.hp.y * kk, bottom = (b.sp.w > 0 ? b.sp.y + b.sp.h : b.hp.y + b.hp.h) * kk;
            for (const float x : b.ticks) c.fill(panel::Box{x * kk - tw / 2, top, tw, bottom - top}, 0, 0.55f);
        } else {
            up = float(hpbar::height(s.look, b.hp.w / 60 * kk, one.self, b.hp.h * kk)) - b.frame.h * kk;
        }
        if (!b.words.empty()) {
            const panel::Box w = box(b.wordsBox);
            c.words.push_back(uisheet::Word{w.x, w.y - up, w.w, w.h, 11 * s.scale, w.h, b.words, "#ffffff",
                                            "word outline centre"});
        }
    }
}

// One's bar over its head: its feet by the game's camera (its place in the world), its height its sprite's tallest
// frame of late; no place - its sprite's box from the pick list
bool barOf(State& s, uint32_t id, const float* at, bool camera, const float view[12], const camera::Projection& p,
           int gameH, float scale, const headbars::Vitals& v, bool self, uint32_t nowMs, headbars::Bars& out) {
    const auto it = s.boxes.find(id);
    if (it == s.boxes.end()) return false;  // not on the screen now
    const auto& box = it->second;
    float fx = (box[0] + box[2]) / 2, fy = box[3];
    if (camera && at) {
        const float c[3] = {at[0] * view[0] + at[1] * view[3] + at[2] * view[6] + view[9],
                            at[0] * view[1] + at[1] * view[4] + at[2] * view[7] + view[10],
                            at[0] * view[2] + at[1] * view[5] + at[2] * view[8] + view[11]};
        own_ground::Tl2 feet{};
        if (own_ground::placeView(p, c, feet) && feet.rhw > 0 && std::isfinite(feet.x) && std::isfinite(feet.y))
            fx = feet.x, fy = feet.y;
    }
    mobhp::Tall& tall = s.talls[id];
    mobhp::keepTall(tall, std::max(0.0f, fy - box[1]), nowMs);
    out = headbars::place(v, self, fx, fy, tall.px, gameH, scale, s.on);
    return true;
}

void collect(State& s, double k, int targetWidth, int targetHeight) {
    const float kk = float(k);
    const int gameW = int(std::lround(float(targetWidth) / kk)), gameH = int(std::lround(float(targetHeight) / kk));
    const uint32_t own = read32(kOwnAccount);
    headbars::Vitals mine;
    charstatus::Status st;
    if (s.on.self && own && readOwnStatus(st)) mine = headbars::Vitals{st.hp, st.hpMost, st.sp, st.spMost};
    std::vector<partywin::MemberHp> party;
    if (s.on.party) party = partywin::membersHp();
    s.ownOurs = s.on.self && mine.hpMost > 0;  // the game's own bar ours whether full (hidden) or not
    for (const partywin::MemberHp& m : party)
        if (m.most > 0 && m.hp >= 0) s.partyOurs.insert(m.id);
    const bool anyShown = headbars::shown(mine, true, s.on) ||
                          std::any_of(party.begin(), party.end(), [&s](const partywin::MemberHp& m) {
                              return headbars::shown(headbars::Vitals{m.hp, m.most}, false, s.on);
                          });
    if (!anyShown) return;
    readActorBoxes(s.boxes);
    readActors(s.actors);
    float view[12];
    const bool camera = readGameCamera(view);
    const camera::Projection p = camera::projectionFor(gameW, gameH);
    const auto placeOf = [&s](uint32_t id) -> const float* {
        for (const ActorAt& a : s.actors)
            if (a.id == id) return a.at;
        return nullptr;
    };
    const float scale = farbars::scaleNow();  // [interface] far_bars, as the monsters' bars
    const uint32_t nowMs = GetTickCount();
    headbars::Bars b;
    if (headbars::shown(mine, true, s.on) &&
        barOf(s, own, placeOf(own), camera, view, p, gameH, scale, mine, true, nowMs, b))
        s.shown.push_back(Shown{b, true, own, mine});
    for (const partywin::MemberHp& m : party) {
        const headbars::Vitals v{m.hp, m.most};
        if (headbars::shown(v, false, s.on) &&
            barOf(s, m.id, placeOf(m.id), camera, view, p, gameH, scale, v, false, nowMs, b))
            s.shown.push_back(Shown{b, false, m.id, v});
    }
}

}  // namespace

void frame(HpBars look, const headbars::Switches& on, double k, int targetWidth, int targetHeight) {
    State& s = state();
    const bool another = look != s.look;
    s.on = on, s.look = look;
    if (on.any() != s.wasOn) {
        s.wasOn = on.any();
        LOG_INFO("head bars: [interface] head_bar_self %d, head_bars_party %d, head_bar_numbers %d, head_bar_ticks %d, "
                 "head_bar_hide_full %d",
                 on.self, on.party, on.numbers, on.ticks, on.hideFull);
    }
    s.shown.clear();
    s.ownOurs = false;
    s.partyOurs.clear();
    // the 3D view keeps the game's own bars (its camera is not the game's; the character left out)
    const bool world = on.any() && k > 0 && inGameWorld() && !view3dwin::active();
    if (world) {
        const std::string map = readGameMap();
        if (map != s.map) {
            s.map = map;
            s.talls.clear();
        }
        s.kk = float(k);
        s.scale = uistyle::partScale(k);
        s.targetW = float(targetWidth), s.targetH = float(targetHeight);
        collect(s, k, targetWidth, targetHeight);
    }
    size_t key = std::hash<float>()(s.kk) ^ (s.shown.size() << 1);
    for (const Shown& one : s.shown) {
        const headbars::Bars& b = one.bars;
        key = key * 1000003u ^ std::hash<std::string>()(b.words) ^ (size_t(std::lround(b.frame.x * 4)) << 7) ^
              (size_t(std::lround(b.frame.y * 4)) << 19) ^ size_t(std::lround(b.hpFill.w * 8)) ^
              (size_t(std::lround(b.spFill.w * 8)) << 11) ^ b.ticks.size();
    }
    std::vector<hpbar::Piece> pieces;
    if (look != HpBars::Game) {
        const uint64_t ms = GetTickCount64();
        for (const Shown& one : s.shown) hpbar::paint(pieces, look, barIn(s, one, ms));
        s.motions.sweep(ms);
    }
    if (key != s.lastKey || another || pieces != s.pieces) {
        s.lastKey = key;
        s.pieces.swap(pieces);
        ++s.gen;
    }
    s.sheet.world = true;
    s.sheet.frame("head bars", world && !s.shown.empty(), false, 0, 0, s.gen,
                  [&](uisheet::Content& c) { fill(s, c); });
    if (!s.shown.empty() && s.shownTold < 5) {
        ++s.shownTold;
        LOG_INFO("head bars: %zu bar(s) over the heads (yours %s; the party's members known on the map %zu)",
                 s.shown.size(), s.ownOurs ? "ours" : "not", s.partyOurs.size());
    }
}

bool ownBarOurs() { return state().ownOurs; }

void holdPartyGauges(std::vector<std::pair<uint32_t, int32_t>>& held) {
    State& s = state();
    if (s.partyOurs.empty()) return;
    // the actor's gauges (win/windows_draw): its HP/SP one at + 0x360 (class 0x696D4C), its other (0x696CB4) at the
    // place its own class keeps it - 3.0.29-beta.65: + 0x364 alone was looked at, other players have it at + 0x394 or
    // + 0x3A4 (FUN_005b46c0, FUN_005ad550: made by the server's 0x0106) and had two bars, over the head and under the
    // feet. Each is told by its class; the window's shown flag at + 0x38
    struct Gauge {
        uint32_t at, table;
    };
    constexpr Gauge kGauges[] = {{0x360, 0x696D4C}, {0x364, 0x696CB4}, {0x394, 0x696CB4}, {0x3A4, 0x696CB4}};
    int found = 0, shownNow = 0;
    for (const uint32_t id : s.partyOurs) {
        const uint32_t actor = actorAddress(id);
        if (!actor || !gameObject(actor)) continue;
        for (const Gauge& g : kGauges) {
            uint32_t gauge = 0, table = 0;
            int32_t shown = 0;
            if (!readGame(actor + g.at, &gauge, 4) || !gauge || !readGame(gauge, &table, 4) || table != g.table)
                continue;
            ++found;
            if (!readGame(gauge + 0x38, &shown, 4) || !shown) continue;
            ++shownNow;
            held.emplace_back(gauge, shown);
            *reinterpret_cast<int32_t*>(uintptr_t(gauge + 0x38)) = 0;
        }
    }
    if (shownNow > 0 && s.heldTold < 3) {
        ++s.heldTold;
        LOG_INFO("head bars: %d of the party's own bar(s) under the feet held out of the game's draw (%d gauge(s) of "
                 "%zu member(s) read)", shownNow, found, s.partyOurs.size());
    } else if (shownNow == 0 && s.noneTold < 1 && !s.shown.empty()) {
        ++s.noneTold;
        LOG_INFO("head bars: no bar of the game's under the party's %zu member(s) shown (%d gauge(s) read)",
                 s.partyOurs.size(), found);
    }
}

}  // namespace uagfx::win::headbarswin
