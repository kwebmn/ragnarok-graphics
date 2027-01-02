#include "win/merc_block.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <ctime>
#include <string>

#include "core/hash64.hpp"
#include "core/merc_block.hpp"
#include "core/settings/strings.hpp"
#include "core/ui_icons.hpp"
#include "core/ui_style.hpp"
#include "pad/win/game_window.hpp"
#include "win/char_block.hpp"
#include "win/companion_facts.hpp"
#include "win/game_memory.hpp"
#include "win/game_wnd.hpp"
#include "win/hud_edit.hpp"
#include "win/log.hpp"
#include "win/party_panel.hpp"
#include "win/uaui.hpp"
#include "win/ui_sheet.hpp"
#include "win/window_input.hpp"
#include "win/window_stack.hpp"
#include "win/words.hpp"

namespace uagfx::win::mercblockwin {
namespace {

namespace mb = uagfx::mercblock;
using settings::Text;
using uapad::gamewindow::Blocker;

constexpr int kFirstClass = 6017, kLastClass = 6046;

mb::Info infoOf(const companionwin::Facts& f, unsigned codePage) {
    mb::Info i;
    i.name = f.words(codePage), i.kind = companion::kindOf(f.known), i.level = f.level;
    i.hp = f.hp, i.maxHp = f.maxHp, i.sp = f.sp, i.maxSp = f.maxSp;
    i.loyalty = f.own[companionwin::kLoyalty];
    const int64_t ends = f.own[companionwin::kEnds];
    i.secondsLeft = ends > 0 ? int(std::max<int64_t>(0, ends - int64_t(std::time(nullptr)))) : 0;
    return i;
}

mb::Texts words(const mb::Info& i) {
    mb::Texts t;
    t.kinds[0] = say(Text::MercArcher), t.kinds[1] = say(Text::MercSpearman), t.kinds[2] = say(Text::MercSwordsman);
    t.level = say(Text::MercLevelShort), t.loyalty = say(Text::MercLoyalty);
    t.left = mb::leftText(i.secondsLeft, say(Text::MercLeftMinutes), say(Text::MercLeftHours));
    return t;
}

// By the party's panel, else by the character block, else at the top left; clear of the other parts
mb::Layout placed(hudlayout::Aside& aside, float scale, int targetW, int targetH) {
    hudlayout::Box party, block;
    if (!partywin::panelBox(party.x, party.y, party.w, party.h)) party = {};
    if (!charpanel::panelBox(block.x, block.y, block.w, block.h)) block = {};
    const bool grouped = party.w > 0;
    return mb::placed(aside, grouped ? party : block, grouped ? block : hudlayout::Box{},
                      hudedit::shownParts({hudlayout::Part::Character, hudlayout::Part::Party}), scale, targetW,
                      hudedit::floorOf(targetH), GetTickCount64());
}

struct Block {
    uisheet::Sheet sheet;  // 3.0.18-beta.39: drawn by uaUI
    int generation = 0;
    uint64_t key = 0;
    bool shown = false, told = false;
    float k = 0;
    int targetW = 0, targetH = 0;
    mb::Info info;
    mb::Show show;
    mb::Layout layout;
    hudlayout::Aside aside;

    void frame(HWND game, bool on, unsigned codePage, double pixels, int w, int h) {
        shown = on && game && pixels > 0 && w > 0 && h > 0 && hired();
        if (shown) look(codePage, float(pixels), w, h);
        block(game);
        sheet.frame("merc block", shown, false, layout.x, layout.y, generation,
                    [this](uisheet::Content& c) { paint(c); });
    }

    void look(unsigned codePage, float pixels, int w, int h) {
        k = pixels, targetW = w, targetH = h;
        const companionwin::Facts its = companionwin::facts(companion::Who::Merc);
        if (!std::exchange(told, true)) LOG_INFO("merc: a mercenary hired - its block shows (class %d)", its.known);
        info = infoOf(its, codePage);
        layout = placed(aside, uistyle::readingScale(pixels), w, h);
        show.open = companionwin::kMerc.now() != 0;
        int cx = 0, cy = 0;
        show.hover = windowstack::hudCursor(cx, cy) &&
                     mb::hit(layout, float(cx) * k - float(layout.x), float(cy) * k - float(layout.y));
        const mb::Info& i = info;
        const uint64_t now = Key64()
                                 .all(i.name, i.kind, i.level, i.hp, i.maxHp, i.sp, i.maxSp, i.loyalty,
                                      (i.secondsLeft + 59) / 60, mb::ending(i.secondsLeft), show.open, show.hover,
                                      layout.w, uistyle::generation(), int(language()))
                                 .value();
        if (std::exchange(key, now) != now) ++generation;
    }

    void block(HWND game) const {  // the game's mouse kept from under it
        if (!shown) return freeMouse(Blocker::MercBlock);
        const mb::Layout& L = layout;
        keepMouse(Blocker::MercBlock, game, targetW, targetH, L.x, L.y, L.w, L.h);
    }

    // 3.0.18-beta.39: its glass (gold while its window is open), the icon, the HP and SP bars, the words
    void paint(uisheet::Content& c) {
        constexpr uint32_t kCard = 0x10141C, kWhite = 0xFFFFFF, kGold = 0xC9A55B, kGold2 = 0xE6CB8A, kHp = 0x5BC07A;
        constexpr uint32_t kSp = 0x5B8CE0;
        const mb::Layout& L = layout;
        const float sc = L.s;
        c.w = float(L.w), c.h = float(L.h);
        c.rect(c.under, L.glass, 12 * sc, kCard, std::max(0.85f, uistyle::panel()), show.open ? kGold2 : kWhite,
               show.open ? 0.9f : show.hover ? 0.22f : 0.10f, (show.open ? 1.6f : 1.0f) * sc);
        const uint32_t rgb = show.open || show.hover ? kGold2 : kGold;
        const int px = std::max(4, int(std::ceil(L.icon.w)));
        const std::string src = sheet.made(
            "battle" + std::to_string(px) + ':' + std::to_string(rgb), px, px,
            [&](panel::Picture& p) { uiicons::draw(p, uiicons::Icon::Battle, 0, 0, float(px), rgb, 1.0f, 1.8f); });
        c.icons.push_back(uisheet::Icon{L.icon.x, L.icon.y, float(px), float(px), 1, src});
        const auto bar = [&](const panel::Box& b, int now, int most, uint32_t colour) {
            const float part = most > 0 ? std::clamp(float(now) / float(most), 0.0f, 1.0f) : 0.0f;
            c.rect(c.under, b, b.h / 2, kWhite, 0.08f);
            if (part > 0) c.rect(c.under, {b.x, b.y, std::max(b.h, b.w * part), b.h}, b.h / 2, colour, 0.92f);
        };
        bar(L.hp, info.hp, info.maxHp, kHp);
        bar(L.sp, info.sp, info.maxSp, kSp);
        c.say(mb::words(L, info, words(info)));
    }
};

Block& its() {
    static Block b;
    return b;
}

}  // namespace

bool hired() {
    if (!inGameWorld() || !companionwin::present(companion::Who::Merc)) return false;
    const int cls = companionwin::facts(companion::Who::Merc).known;
    return cls >= kFirstClass && cls <= kLastClass;
}

bool toggle() {
    if (!inGameWorld()) return false;
    if (gamewnd::remove(companionwin::kMercWindow)) {
        LOG_INFO("merc: its window closed from the block (the game's 0x84 deleted)");
        return true;
    }
    if (!companionwin::present(companion::Who::Merc)) return false;
    const uint32_t made = gamewnd::make(companionwin::kMercWindow);
    LOG_INFO("merc: its window opened from the block (the game's 0x84 %s)", made ? "made" : "not made");
    return made != 0;
}

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    its().frame(game, on, codePage, k, targetWidth, targetHeight);
}

bool mouse(HWND game, UINT m, WPARAM, LPARAM lp, LRESULT& result) {
    const Block& b = its();
    if (!b.shown || (!mouseButton(m) && m != WM_MOUSEWHEEL)) return false;
    float x = 0, y = 0;
    if (!pointerInTarget(game, m, lp, b.k, b.targetW, b.targetH, x, y, nullptr)) return false;
    if (!mb::hit(b.layout, x - float(b.layout.x), y - float(b.layout.y))) return false;
    if (m == WM_LBUTTONDOWN) toggle();
    return result = 0, true;  // the click is the block's, not the world's
}

}  // namespace uagfx::win::mercblockwin
