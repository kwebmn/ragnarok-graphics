#pragma once
#include <windows.h>

#include "core/frame.hpp"
#include "core/game_packets.hpp"

namespace uagfx::gpu {
class Renderer;
}

namespace uagfx::win::targetpanel {

// 3.0.11-beta.38 (stage 7 of the new interface; the owner: «делай карточку цели»): [interface] target - the monster
// the character fights in a card at the top middle (core/target_card). The game keeps no target of its own the
// driver can read, so the hits tell it: the one the character hits (0x008a, 0x01de, 0x0114 from its own id), else
// the one hitting it; gone when it vanishes (0x0080) or after 12 seconds without a hit. Which monster: the world's
// actor of that id (world + 0x18, actor + 0x208 its id, + 0x20C its class - FUN_004ebd10, FUN_0054aee0) by the
// reference pack. Under the game's own windows when one stands at the top middle (the hotkeys' bar). On the game's
// thread.
void packet(const packets::Event& e);
// 3.0.11-beta.99 (the owner: «hp для мобов должно быть доступно и в обычном режиме»): the one the character fights,
// whether the card is on or not (the HP bars' and the ring's target with the mouse); 0 none
uint32_t fighting();
// 3.0.24-beta.116 (the 3D combat concept https://uaro.kiev.ua/docs/combat-3d/: the card shows the locked monster): the
// 3D view's lock, 0 none - the card's monster while it is in the world, before the one the hits tell
void prefer(uint32_t id);
// 3.0.11-beta.86: padHints - [interface] pad_hints, the controller's buttons at the card's end while played with it
// 3.0.27-beta.12 (RO Classic+ idea 17): whom - [interface] target_of_target, its level line says whom the monster hits
// (a hit's target within 5 s; a name not heard asked of the server); bossFrame - [interface] boss_frame, an MVP's card
// framed gold, a boss's violet, its distance in cells, and with no target a boss in sight shown (the card off too)
void frame(HWND game, bool on, bool padHints, bool whom, bool bossFrame, unsigned codePage, double k, int targetWidth,
           int targetHeight);
void beforeGameDraw();  // the name of whom the target hits asked, inside the game's frame
void draw(FrameRecord& record, gpu::Renderer& renderer);
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
// 3.0.11-beta.41: the class of the world's actor with this id (the chat's battle log names monsters by it); -1 none
int actorClass(uint32_t id);

}  // namespace uagfx::win::targetpanel
