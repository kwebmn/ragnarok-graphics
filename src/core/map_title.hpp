#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "core/config_choices.hpp"
#include "core/settings/lang.hpp"
#include "core/window_panel.hpp"

namespace uagfx::refindex {
struct Index;
}

namespace uagfx::maptitle {

// 3.0.29-beta.62 (the owner 31.12 «есть такая фишка в новых клиентах, когда заходишь на карту там по центру вверху
// пишется на какую карту ты зашел и красиво так»): [interface] map_title - the place's name at the top of the screen
// on entering it, for four seconds: on a dark ribbon with the place's sign, in large golden letters, or on a small
// plate; under it what it is - a town, a field or a dungeon with the levels of its monsters. No Windows here.

enum class Kind : uint8_t { Town, Field, Dungeon, Castle, Arena, Other };
struct Title {
    std::string name;  // «Payon Cave»; empty: the client has none
    Kind kind = Kind::Other;
    int low = 0, high = 0;  // the levels of its monsters (its bosses and what never moves left out); 0 none
};
// `names`: the client's table (refindex::mapNames); no index: the kind by the map's own name, no levels
Title of(const std::string& map, const std::map<std::string, std::string>& names, const refindex::Index* ix);
std::string caption(const Title& t, settings::Lang l);  // «Dungeon · monsters of level 8-15»; empty: nothing to say
// A house's room or a castle's hall: no name for it
bool room(const std::string& map, const refindex::Index* ix);

// Whose name is due: another place than the last one named. A room has none, and the way back out of it is no new
// place; after the login the place is named again
class Watch {
public:
    // each frame; `world`: a map's game mode, `here`: the character stands there. Due until it is named or passed
    bool due(bool world, bool here, const std::string& map);
    void named(const std::string& map) { last_ = map, passed_.clear(); }
    void passed(const std::string& map) { passed_ = map; }

private:
    std::string last_, passed_;
};

// What is drawn `t` seconds after it came, the target's pixels
struct Sizes {
    float w = 0, h = 0, size = 1;    // the target's; the interface's own size
    float clear = 0;                 // the lower edge of the panels at the top's middle
    bool moves = true;               // [interface] animations: it opens, its letters close up
    std::vector<float> ems;          // each letter's advance, in the face's own size
    float nameEm = 0, captionEm = 0;  // the plate's words' widths, in their size
};
struct Letter {
    float x = 0, alpha = 0;  // its pen, its own opacity
};
struct Scene {
    float alpha = 0;  // the whole one's; 0: over
    panel::Box ribbon;              // the ribbon, or the plate
    float hair = 0;                 // its golden lines' thickness
    float signX = 0, signY = 0, signSide = 0;  // the sign's middle, its drawing's scale (the page's unit)
    float px = 0, base = 0;         // the name's size and its base line
    std::vector<Letter> letters;
    panel::Box line;                // the golden letters' line under them
    panel::Box words;               // the plate's name
    panel::Box caption;
    float captionPx = 0;            // 0: nothing under the name
};
Scene at(MapTitleLook look, const Sizes& in, float t);
constexpr float kSeconds = 4.1f;

// The pictures it is made of, premultiplied. A letter by its coverage: its golden face (`up`: its first row over the
// base line), and the soft dark round it, `pad` pixels more on each side
void paintFace(const std::vector<uint8_t>& cover, float up, float px, panel::Picture& to);
void paintShade(const std::vector<uint8_t>& cover, int w, int h, int pad, float strength, panel::Picture& to);
void paintRibbon(panel::Picture& to);  // one row, dark in its middle, nothing at its ends
void paintHair(panel::Picture& to);    // one row of gold the same way
void paintSign(Kind kind, float cx, float cy, float scale, panel::Picture& to);  // its lines
void paintBadge(Kind kind, float scale, panel::Picture& to);  // the sign in its dark circle with a golden edge
constexpr float kBadgeSide = 50;  // its side in the page's units
void paintDiamond(float scale, panel::Picture& to);  // the golden letters' line has one in its middle
constexpr float kDiamondSide = 20;

}  // namespace uagfx::maptitle
