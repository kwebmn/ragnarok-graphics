#pragma once
#include <cstdint>
#include <map>
#include <vector>

#include "core/config_choices.hpp"
#include "core/uaui_mesh.hpp"

namespace uagfx::hpbar {

// 3.0.29-beta.62 (the owner 31.12 «когда бьют то на персонаже она не меняется. возможно надо подумать как сделать эту
// полоску более красивее но под стиль старой»): [interface] hp_bars - the HP bars under the characters drawn anew in
// the game's own places (win/hp_bars): yours, the homunculus', the mercenary's (HP over SP) and the party's (HP). The
// game's is 60 pixels wide and moves by whole ones - a blow under 1.7 % of the HP moves it by one or not at all. Here
// what a blow took lights white, turns amber and draws in, two pixels wide at least: every blow is seen.
// 3.0.29-beta.76 (the owner 2.01.2027: «с полосками хп чтото не получилось, старые»): as large to the picture as in the
// window they were chosen in - on a whole 4K screen they were the game's own small ones (core/gauge_scale byPicture) -
// and the monsters' (win/mob_hp) in the same look.

// What a bar tells at a moment (Motion::now): shares of its width, and how far its last change has gone
struct Now {
    float share = 0;                // of HP
    float lost = 0, heat = 1;       // the part the blows took, right of the share: drawing in; 0 white .. 1 amber
    float gainFrom = 0, light = 0;  // the part healed, from there to the share: its light 1 .. 0
    float flash = 0;                // the frame's own light after a blow, 1 .. 0
};
constexpr uint64_t kHoldMs = 300, kDrawInMs = 450;  // the part lost stands, then draws in
constexpr uint64_t kFlashMs = 240, kLightMs = 700;  // the frame after a blow, the part healed

class Motion {
public:
    void step(int hp, int most, uint64_t ms);  // the HP as the game has it now; the first ones light nothing
    Now now(uint64_t ms) const;
    bool moving(uint64_t ms) const;  // something still lights or draws in

private:
    float lostAt(uint64_t ms) const;  // HP still drawing in
    int hp_ = -1, most_ = 0;
    float was_ = 0;     // HP before the blows that still draw in
    float before_ = 0;  // HP before the last healing
    uint64_t blowAt_ = 0, gainAt_ = 0;  // 0: none of late
};

// A flat or a top-to-bottom shaded box of whole pixels, its colours #rrggbbaa
struct Piece {
    int x = 0, y = 0, w = 0, h = 0;
    uint32_t top = 0, bottom = 0;
};
inline bool operator==(const Piece& a, const Piece& b) {
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h && a.top == b.top && a.bottom == b.bottom;
}
enum class Tone : uint8_t { Green, Violet, Gold };  // of the HP that is not low: everyone's, a boss', an MVP's
struct Bar {
    float middle = 0, top = 0;  // the game's gauge: its top's middle, the target's pixels
    float unit = 1;             // the target's pixels in one of the gauge's (60 x 9, HP alone 60 x 5)
    Now hp;
    float sp = -1;      // its share; below 0: HP alone
    bool low = false;   // HP red
    Tone tone = Tone::Green;
    bool ticks = false;    // [interface] head_bar_ticks - a mark each tenth
    bool hitting = false;  // a monster that hits you ([interface] who_hits): a red edge round it all
    // 3.0.29-beta.67 (the check of .66 over the MCP: over the heads the new bars half as thick as the plain ones): HP's
    // strip at least so many of the target's pixels tall, SP's three fifths of it; 0 the gauge's own height
    float tall = 0;
};
void paint(std::vector<Piece>& to, HpBars look, const Bar& b);
void meshOf(uaui::Triangles& to, const std::vector<Piece>& pieces);  // ... for the card (uikit/triangles): a crowd's
int height(HpBars look, float unit, bool sp, float tall = 0);  // the target's pixels, its frame with it
float topOver(HpBars look, float bottom, float unit, bool sp, float tall = 0);  // Bar::top: it ends at `bottom`
// A plain bar's box (HP's strip alone, a dark edge of `edge` round it) in a look: as wide with its frame, its strip no
// thinner, its foot where that one's was
Bar inPlaceOf(HpBars look, float x, float y, float w, float h, float edge);

// red under a quarter, as the game's own counts its whole per cent
bool low(int hp, int most);
float share(int now, int most);  // 0..1; no most: 0

// A gauge of the game's under a character: where it stands in the game's pixels, whose HP (and SP) it tells
struct Gauge {
    uint32_t whose = 0;  // 0 yours, 1 your homunculus', 2 your mercenary's; another's: the gauge itself
    int x = 0, y = 0, w = 0, h = 0;
    int hp = 0, most = 0, sp = 0, spMost = 0;
    bool withSp = false;
};
bool full(const Gauge& g);
// ... drawn anew at the same place: `k` the target's pixels in one of the game's, `scale` [interface] far_bars' -
// toward its top's middle, as the game's own goes (core/gauge_scale)
Bar barOf(const Gauge& g, const Now& now, float k, float scale);

// The bars' motions, each by whose it is; one not stepped for a while is let go (another's may get its key)
class Motions {
public:
    const Motion& step(uint32_t whose, int hp, int most, uint64_t ms);
    void sweep(uint64_t ms);

private:
    struct Kept {
        Motion motion;
        uint64_t ms = 0;
    };
    std::map<uint32_t, Kept> all_;
};

}  // namespace uagfx::hpbar
