#include "win/hp_bars.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "core/char_status.hpp"
#include "core/config.hpp"
#include "core/hp_bar.hpp"
#include "core/ui_style.hpp"
#include "win/companion_facts.hpp"
#include "win/far_bars.hpp"
#include "win/game_memory.hpp"
#include "win/game_wnd.hpp"
#include "win/log.hpp"
#include "win/ui_sheet.hpp"

namespace uagfx::win::hpbarswin {
namespace {

// uaRO.exe's gauges: the manager's windows too. 60 x 9 (FUN_0044a770), HP over SP read from the session - whose at
// + 0x90: 0 yours, 1 the homunculus', 2 the mercenary's; 60 x 5 (FUN_0044a3b0), the numbers its own, the server's
// 0x0106: + 0x90 SP too, + 0x94 HP, its most, SP, its most; the cast's, 60 x 6, right under
constexpr uint32_t kOwnGauge = 0x696D4C, kPartyGauge = 0x696CB4, kCastGauge = 0x696C18, kKind = 0x90;

struct State {
    uisheet::Sheet sheet;
    int gen = 0;
    bool told = false, on = false;
    HpBars look = HpBars::Game;
    std::vector<hpbar::Gauge> gauges;     // as the game's last draw of its windows had them
    std::vector<std::array<int, 4>> casts;
    int missed = 0;  // frames since that draw
    hpbar::Motions motions;
    std::vector<hpbar::Piece> pieces;
    std::vector<uisheet::Word> words;
    int shownTold = 0;
};

State& state() {
    static State s;
    return s;
}

// What it tells; false: not known (another build's numbers) - the game draws it itself
bool numbersOf(uint32_t at, uint32_t cls, hpbar::Gauge& g) {
    int32_t own[5] = {};
    if (!readGame(at + kKind, own, cls == kOwnGauge ? 4 : sizeof own)) return false;
    g.withSp = cls == kOwnGauge || own[0] != 0;
    if (cls == kPartyGauge) {
        g.whose = at;
        g.hp = own[1], g.most = own[2], g.sp = own[3], g.spMost = own[4];
        return true;
    }
    if (own[0] == 1 || own[0] == 2) {
        const companionwin::Facts f = companionwin::facts(own[0] == 1 ? companionwin::Who::Homun
                                                                      : companionwin::Who::Merc);
        g.whose = uint32_t(own[0]);
        g.hp = f.hp, g.most = f.maxHp, g.sp = f.sp, g.spMost = f.maxSp;
        return true;
    }
    charstatus::Status mine;
    if (own[0] != 0 || !readOwnStatus(mine)) return false;
    g.hp = mine.hp, g.most = mine.hpMost, g.sp = mine.sp, g.spMost = mine.spMost;
    return true;
}

// Its numbers under it ([interface] head_bar_numbers), under the cast's gauge when there is one
uisheet::Word numbersUnder(const State& s, const hpbar::Gauge& g, const hpbar::Bar& b, float k) {
    float top = b.top + float(hpbar::height(s.look, b.unit, g.withSp));
    for (const std::array<int, 4>& c : s.casts)
        if (std::abs(2 * c[0] + c[2] - 2 * g.x - g.w) <= 4 && c[1] >= g.y && c[1] <= g.y + g.h + 3)
            top = std::max(top, b.top + float(c[1] + c[3] - g.y) * b.unit);
    const float w = 140 * b.unit, h = 13 * b.unit;
    const float px = 11 * uistyle::partScale(k) * b.unit / k;
    return uisheet::Word{b.middle - w / 2, top, w, h, px, h, headbars::numbers(g.hp, g.most), "#ffffff",
                         "word outline centre"};
}

}  // namespace

void frame(HpBars look, const headbars::Switches& on, double k, int targetWidth, int targetHeight) {
    State& s = state();
    if (look != s.look || !s.told) {
        s.told = true;
        s.look = look;
        LOG_INFO("hp bars: [interface] hp_bars = %s", hpBarsToken(look));
    }
    s.on = look != HpBars::Game && k > 0 && inGameWorld() && uaui::ready();
    if (!s.on || ++s.missed > 2) s.gauges.clear();  // the game draws its windows each frame
    std::vector<hpbar::Piece> pieces;
    std::vector<uisheet::Word> words;
    const uint64_t ms = GetTickCount64();
    const float kk = float(k), scale = farbars::scaleNow();
    for (const hpbar::Gauge& g : s.gauges) {
        const hpbar::Motion& motion = s.motions.step(g.whose, g.hp, g.most, ms);
        if (on.hideFull && hpbar::full(g)) continue;
        hpbar::Bar b = hpbar::barOf(g, motion.now(ms), kk, scale);
        b.ticks = on.ticks;
        hpbar::paint(pieces, look, b);
        if (on.numbers && g.most > 0) words.push_back(numbersUnder(s, g, b, kk));
    }
    s.motions.sweep(ms);
    if (pieces != s.pieces || words != s.words) {
        s.pieces.swap(pieces), s.words.swap(words);
        ++s.gen;
    }
    s.sheet.world = true;
    s.sheet.frame("hp bars", s.on && !s.pieces.empty(), false, 0, 0, s.gen, [&](uisheet::Content& c) {
        c.w = float(targetWidth), c.h = float(targetHeight);
        for (const hpbar::Piece& p : s.pieces)  // their own colours in every theme, as the game's
            c.fills.push_back(
                uikit::Fill{float(p.x), float(p.y), float(p.w), float(p.h), p.top, p.bottom, p.top != p.bottom});
        c.words = s.words;
    });
    if (!s.gauges.empty() && s.shownTold < 3) {
        ++s.shownTold;
        const hpbar::Gauge& g = s.gauges.front();
        const char* whose = g.whose == 0 ? "yours" : g.whose == 1 ? "the homunculus'" : "another's";
        if (g.whose == 2) whose = "the mercenary's";
        LOG_INFO("hp bars: %zu of the game's bar(s) under the characters drawn anew - the first (%s) %d x %d at "
                 "%d, %d, HP %d of %d, %zu box(es) in all", s.gauges.size(), whose, g.w, g.h, g.x, g.y, g.hp, g.most,
                 s.pieces.size());
    }
}

std::vector<std::array<int, 4>> take(std::vector<std::pair<uint32_t, int32_t>>& held) {
    State& s = state();
    std::vector<std::array<int, 4>> boxes;
    s.gauges.clear(), s.casts.clear();
    s.missed = 0;
    if (!s.on) return boxes;
    gamewnd::each([&](uint32_t at) {
        const uint32_t cls = read32(at);
        if (cls != kOwnGauge && cls != kPartyGauge && cls != kCastGauge) return false;
        const uint32_t shown = read32(at + gamewnd::kShown);
        std::array<int, 4> box{};
        if (!shown || !readGame(at + gamewnd::kRect, box.data(), sizeof box) || box[2] <= 0 || box[3] <= 0 ||
            box[2] > 512 || box[3] > 64)
            return false;
        if (cls == kCastGauge) {
            s.casts.push_back(box);
            return false;
        }
        hpbar::Gauge g;
        g.x = box[0], g.y = box[1], g.w = box[2], g.h = box[3];
        if (!numbersOf(at, cls, g)) return false;
        s.gauges.push_back(g);
        boxes.push_back(box);
        held.emplace_back(at, int32_t(shown));
        write32(at + gamewnd::kShown, 0);
        return false;
    });
    return boxes;
}

}  // namespace uagfx::win::hpbarswin
