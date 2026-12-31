#include "win/mob_casts.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

#include "core/cast_bar.hpp"
#include "core/hotbar_panel.hpp"
#include "core/mob_casts.hpp"
#include "core/settings/strings.hpp"
#include "core/ui_style.hpp"
#include "win/cast_bar.hpp"
#include "win/client_tables.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/log.hpp"
#include "win/real_ddraw.hpp"
#include "win/ui_sheet.hpp"
#include "win/view3d.hpp"

namespace uagfx::win::mobcastwin {
namespace {

namespace cb = uagfx::castbar;

// uaRO.exe's, as win/cast_bar's for the hero: an actor's cast gauge (+0x220, a UI window of the class FUN_0044a110
// makes), the cast's end (+0x22C) and start (+0x230) by timeGetTime; the gauge's place (+0x14: x, y, w, h) and shown
// flag (+0x38); an actor's class (+0x20C); the character's own account
constexpr uint32_t kGauge = 0x220, kCastEnd = 0x22C, kCastStart = 0x230, kGaugeClass = 0x696C18, kRect = 0x14;
constexpr uint32_t kShown = 0x38, kActorClass = 0x20C, kOwnAccount = 0x771F7C;
using TimeFn = DWORD(WINAPI*)();

struct Label {
    cb::Data data;
    cb::Layout layout;
};

// A skill's words and icon, looked up once (the icon at the scale it was made for)
struct Named {
    std::string words;
    std::string aegis;
    const panel::Picture* icon = nullptr;
    float iconScale = 0;
};

struct State {
    uisheet::Sheet sheet;
    int gen = 0;
    bool on = false, onTold = false;
    mobcasts::Casts casts;                          // each caster's skill, as its 0x013e named it
    std::unordered_map<uint32_t, uint32_t> hidden;  // a monster's id -> the game's gauge hidden for its label
    std::unordered_map<uint16_t, Named> named;
    std::vector<Label> labels;
    std::vector<ActorAt> actors;
    int targetW = 0, targetH = 0;
    unsigned codePage = 0;
    int heard = 0, hideTold = 0, shownTold = 0, restoreTold = 0;
};

State& state() {
    static State s;
    return s;
}

DWORD gameTime() {  // the gauge's clock (the game's own winmm), as win/cast_bar's
    static TimeFn fn = [] {
        const HMODULE winmm = GetModuleHandleA("winmm.dll");
        return winmm ? reinterpret_cast<TimeFn>(reinterpret_cast<void*>(GetProcAddress(winmm, "timeGetTime")))
                     : nullptr;
    }();
    return fn ? fn() : GetTickCount();
}

// The game's gauges hidden for the labels shown again - each only while it is still its actor's live one (one the game
// took away at the cast's end is freed memory, never written)
void restoreAll(State& s) {
    int back = 0;
    for (const auto& [id, gauge] : s.hidden) {
        const uint32_t actor = actorAddress(id);
        if (actor && read32(actor + kGauge) == gauge && read32(gauge) == kGaugeClass && write32(gauge + kShown, 1))
            ++back;
    }
    if (!s.hidden.empty() && s.restoreTold < 10) {
        ++s.restoreTold;
        LOG_INFO("monster casts: the labels gone - %d of the game's %zu gauge(s) over the monsters shown again", back,
                 s.hidden.size());
    }
    s.hidden.clear();
}

const Named& namedOf(State& s, uint16_t skill, float scale) {
    Named& n = s.named[skill];
    if (n.aegis.empty() && n.words.empty()) {
        n.aegis = clienttables::skillAegis(skill);
        n.words = mobcasts::nameOf(clienttables::skillWords(n.aegis, s.codePage), n.aegis);
        if (n.words.empty()) n.words = "#" + std::to_string(skill);
    }
    if (!n.aegis.empty() && n.iconScale != scale) {
        n.iconScale = scale;
        n.icon = clienttables::icon(hotbar::lowered(n.aegis), cb::iconSide(scale), 4 * scale);
    }
    return n;
}

void frameInner(HWND game, bool on, double k, int targetWidth, int targetHeight) {
    State& s = state();
    if (on != s.on || !s.onTold) {
        s.on = on;
        s.onTold = true;
        LOG_INFO("monster casts: [interface] monster_casts = %d", on ? 1 : 0);
    }
    s.labels.clear();
    if (!on || !game || k <= 0 || targetWidth <= 0 || targetHeight <= 0 || !inGameWorld()) {
        restoreAll(s);
        if (!on) s.casts = mobcasts::Casts();
        return;
    }
    const DWORD now = gameTime();
    s.casts.prune(GetTickCount());
    readActors(s.actors);
    const uint32_t own = read32(kOwnAccount);
    const float scale = uistyle::partScale(k), kk = float(k);
    const settings::Lang lang = language();
    const char decimal = lang == settings::Lang::En ? '.' : ',';
    const std::string unit = settings::tr(lang, settings::Text::CastSeconds);
    const bool view3d = view3dwin::active();
    std::unordered_map<uint32_t, uint32_t> live;
    for (const ActorAt& a : s.actors) {
        if (a.id == own || !mobcasts::monster(int(read32(a.actor + kActorClass)))) continue;
        const uint32_t gauge = read32(a.actor + kGauge);
        if (!gauge || read32(gauge) != kGaugeClass) continue;
        const DWORD end = read32(a.actor + kCastEnd), start = read32(a.actor + kCastStart);
        int32_t r[4] = {0, 0, 0, 0};  // the gauge's place: the game moves it over its actor each frame
        if (!readGame(gauge + kRect, r, sizeof r) || r[2] <= 0 || r[2] > 400 || end <= start) continue;
        if (read32(gauge + kShown) && write32(gauge + kShown, 0) && s.hideTold < 20) {
            ++s.hideTold;
            LOG_INFO("monster casts: the game's gauge over the monster %u (class %u) at %d,%d (%dx%d) hidden for the "
                     "label - the skill %u, %u ms", a.id, read32(a.actor + kActorClass), r[0], r[1], r[2], r[3],
                     unsigned(s.casts.skillOf(a.id)), unsigned(end - start));
        }
        live[a.id] = gauge;
        if (view3d) {  // its head out of the eye's sight behind the ground: no label (as the monsters' HP bars)
            const float head[3] = {a.at[0], a.at[1] - 12.0f, a.at[2]};
            if (!view3dwin::seenActor(a.id, head)) continue;
        }
        Label L;
        if (const uint16_t skill = s.casts.skillOf(a.id)) {
            const Named& n = namedOf(s, skill, scale);
            L.data.name = n.words;
            L.data.icon = n.icon;
        }
        const int total = int(end - start), past = std::clamp(int(now - start), 0, total);
        L.data.done = float(past) / float(total);
        L.data.left = cb::seconds(total - past, decimal, unit);
        const int centre = int(std::lround((float(r[0]) + float(r[2]) / 2) * kk));
        const int top = int(std::lround(float(r[1]) * kk));
        L.layout = cb::layout(L.data, centre, top, scale);
        s.labels.push_back(std::move(L));
    }
    s.hidden.swap(live);  // the ones no longer live: the game's to free, never written
    if (!s.labels.empty() && s.shownTold < 10) {
        ++s.shownTold;
        LOG_INFO("monster casts: %zu label(s) over the monsters casting (the first: «%s · %s»)", s.labels.size(),
                 s.labels[0].data.name.c_str(), s.labels[0].data.left.c_str());
    }
}

void fillSheet(State& s, uisheet::Content& c) {
    c.w = float(s.targetW), c.h = float(s.targetH);
    for (const Label& L : s.labels)
        castwin::fillLabel(c, s.sheet, L.layout, L.data, float(L.layout.x), float(L.layout.y));
}

}  // namespace

void packet(const packets::Event& e) {
    const auto* c = std::get_if<packets::Casting>(&e);
    if (!c || c->source == read32(kOwnAccount)) return;
    State& s = state();
    if (!s.on) return;
    s.casts.begin(c->source, c->skill, GetTickCount());
    if (s.heard < 20) {
        ++s.heard;
        LOG_INFO("monster casts: %u casts the skill %u for %u ms", unsigned(c->source), unsigned(c->skill),
                 unsigned(c->ms));
    }
}

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.codePage = codePage;
    frameInner(game, on, k, targetWidth, targetHeight);
    s.targetW = targetWidth, s.targetH = targetHeight;
    s.sheet.world = true;
    s.sheet.frame("monster casts", !s.labels.empty(), false, 0, 0, ++s.gen,
                  [&](uisheet::Content& c) { fillSheet(s, c); });
}

}  // namespace uagfx::win::mobcastwin
