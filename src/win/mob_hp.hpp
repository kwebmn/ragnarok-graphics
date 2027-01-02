#pragma once
#include <windows.h>

#include <cstdint>
#include <unordered_map>
#include <unordered_set>

#include "core/config_choices.hpp"
#include "core/frame.hpp"
#include "core/game_packets.hpp"

namespace uagfx::gpu {
class Renderer;
}

namespace uagfx::win::mobhpwin {

// 3.0.11-beta.95 (the owner: «Полоски HP мобов - всем показывай»; the concept «Контроллер в интерфейсе uaRO»,
// «Полоски HP монстров»): HP bars over the monsters' heads (core/mob_hp) - the per cent from their name lines (0x0195
// through win/packet_tap), each bar over its sprite's box from the game's pick list, under the driver's panels and
// the game's cursor; the target's wider with its per cent beside. [interface] mob_hp. On the game's thread.
// 3.0.11-beta.99 (the owner: «hp для мобов должно быть доступно и в обычном режиме»): the target with the mouse is the
// monster under its cursor (win/world_mouse), else the one the character fights whether the target's card is on or
// not; the bars go where the world ends - under the game's own windows, names and cursor.
void packet(const packets::Event& e);
// 3.0.29-beta.76: `look` [interface] hp_bars - theirs as the characters' own (core/hp_bar); `game`: the plain ones
void frame(HWND game, MobHp mode, HpBars look, double k, int targetWidth, int targetHeight);
// 3.0.11-beta.293: [interface] mob_hp_percent - the per cent's plate by the target's bar
void setPercent(bool on);
// 3.0.13-beta.3: [interface] boss_bars - an MVP's bar wider and gold, another boss's violet
void setBossBars(bool on);
// 3.0.13-beta.13: [interface] who_hits - the monsters that hit the character of late framed red, «⚔ N» over it
void setWhoHits(bool on);
void draw(FrameRecord& record, gpu::Renderer& renderer);
// 3.0.27-beta.10 (#291, Tab's «bosses first»): every monster class's rank by the reference - 1 a boss, 2 an MVP (a boss
// with an MVP's reward), the plain ones not in it; `generation` grows each time it is built anew (none loaded: 0)
const std::unordered_map<uint16_t, int>& classRanks(uint32_t& generation);
// 3.0.27-beta.11 (RO Classic+ idea 10): the monster classes that do not attack first (the reference's mob_db mode
// without 0x04 - [interface] target_skip_passive); `generation` its build, 0 before the reference is loaded
const std::unordered_set<uint16_t>& passiveClasses(uint32_t& generation);
int hp(uint32_t id);  // the per cent the bars show for it; -1 none (not known, or the bars off)
// 3.0.11-beta.100: «Усі» - the monsters on the screen not known yet asked of the server, before the game draws its
// windows (inside its frame, where its own mouse asks a name)
void beforeGameDraw();
// A monster's bar's top in the game's pixels over its box, for the target's chevron to stand over it; false: none
bool targetBarTop(uint32_t id, const float box[4], int screenHeight, float& top);

}  // namespace uagfx::win::mobhpwin
