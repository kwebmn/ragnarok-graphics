#pragma once
#include <cstdint>
#include <string>

namespace uagfx::padlayout {

// 3.0.27-beta.14 (RO Classic+ idea 11: «своя раскладка для геймпада, включается сама; с геймпадом всё на четверть
// крупнее»): [interface] pad_layout - the parts by the controller's own layout while it is played with
// (uaro-graphics\hud-layout-pad.txt, a character's own <name>-pad.txt; the mouse's until changed for it); pad_bigger -
// the interface a quarter larger then. The side follows core/input_mode's shown one held kSettleMs: a key pressed or
// the mouse touched while on the controller moves nothing
constexpr uint64_t kSettleMs = 3000;
constexpr float kBigger = 1.25f;
class Side {
public:
    bool pad(bool padShown, uint64_t nowMs);  // the side now: true the controller's
private:
    bool side_ = false, counting_ = false;
    uint64_t since_ = 0;
};
std::string padPath(const std::string& path);  // «...\hud-layout.txt» -> «...\hud-layout-pad.txt»
float bigger(float size, bool padSide);        // the interface's size on the controller's side

}  // namespace uagfx::padlayout
