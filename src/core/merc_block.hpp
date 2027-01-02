#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/companion_card.hpp"
#include "core/hud_layout.hpp"
#include "core/window_panel.hpp"

namespace uagfx::mercblock {

// 3.0.11-beta.216 (the owner: «в интерфейсе нету управления наемниками»): the hired mercenary's block on the screen -
// under the party's panel, or the character block - its kind and level, its name, HP and SP bars, the contract's time
// left (warm in its last five minutes) and its loyalty; a click opens or closes its window (the game's Ctrl+R
// window, our «Найманець»: its skills, dismiss). The server leads it alone (uAthena takes no orders for it). The parts
// that need no Windows (win/merc_block).
struct Info {
    companion::Kind kind = companion::Kind::Swordsman;
    std::string name;  // UTF-8
    int level = 0, hp = 0, maxHp = 0, sp = 0, maxSp = 0, loyalty = 0;
    int secondsLeft = 0;  // the contract's
};
// «ще 24 хв» / «ще 1 год 05 хв» (a started minute counts); empty once ended
std::string leftText(int seconds, const std::string& minutes, const std::string& hours);
bool ending(int seconds);  // its last five minutes

struct Texts {
    std::string kinds[3], level;  // level: «Рв. {1}»
    std::string left;             // the time left, as leftText made it
    std::string loyalty;          // «Вірність»
};
struct Show {
    bool hover = false;
    bool open = false;  // its card shows: edged gold
};
struct Layout {
    float s = 1;
    int x = 0, y = 0, w = 0, h = 0;
    panel::Box glass, icon, kind, level, name, hpText, hp, sp, left, loyalty;
};
// `width` the character block's (never narrower than its own); its top left at (left, top)
Layout layout(int left, int top, int width, float scale);
// Under the panel it stands by - the party's, else the character block (w 0: neither, the corner) - or over it where
// the screen ends there (3.0.29-beta.86: put at the foot, that one sent it out of the picture), clear of `other`, the
// one of the two it does not stand by (w 0: none); whole on the screen, down to `floor`
Layout beside(const hudlayout::Box& by, const hudlayout::Box& other, float scale, int targetW, int floor);
// ... and where one of the other parts `shown` now has that place, clear of them all and of those two
// (hudlayout::Aside): 3.0.29-beta.88 (seen live) - with the character block at the screen's right foot it stood over
// the buffs there. `shown` is without the two: their boxes here are this frame's
Layout placed(hudlayout::Aside& aside, const hudlayout::Box& by, const hudlayout::Box& other,
              const std::vector<hudlayout::Box>& shown, float scale, int targetW, int floor, uint64_t ms);
bool hit(const Layout& L, float x, float y);

enum class Align : uint8_t { Left, Right, Center };
struct Words {
    panel::Box box;
    std::string text;  // UTF-8
    uint32_t rgb = 0xEEF2F8;
    float px = 12;
    bool bold = false;
    Align align = Align::Left;
};
std::vector<Words> words(const Layout& L, const Info& i, const Texts& t);

}  // namespace uagfx::mercblock
