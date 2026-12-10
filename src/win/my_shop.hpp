#pragma once
#include <windows.h>

#include <cstdint>

#include "core/frame.hpp"
#include "core/game_packets.hpp"

namespace uagfx::gpu {
class Renderer;
}

namespace uagfx::win::myshopwin {

// 3.0.11-beta.166 (task 4 of the remaining windows, the merchant's: one's own open shop): [interface] my_shop - the
// game's own-shop window (UI window 0x2D at g_windowMgr + 0x150, class 0x69B478, SendMsg FUN_004b0a60) as a card
// (core/my_shop): the things still for sale as the session keeps them (+0xF7C: a node's ITEM_INFO at +8, how many
// +0x10, the price +0x18), the shop's sign (0x772D98, a char*), «Закрити лавку» its own close (6 / 0x87: the game
// closes the shop); the game's window hidden (its shown flag 0). On the game's thread.
void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight);
void draw(FrameRecord& record, gpu::Renderer& renderer);
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
bool shown();
// 3.0.25-beta.19 (R-TWJ76D, R-KQNW22): the game's own-shop window there - the character's own shop open (whether
// shown or not; the server's @autotrade ends the game's connection by notice 15 then)
bool open();
// 3.0.18-beta.143: the server's sales from one's own shop (0x0137) into «Продажі»
void packet(const packets::Event& e);
void setChime(bool on);  // 3.0.24-beta.23: [interface] sale_chime - a soft chime when a thing sells
void beforeGameDraw();
enum class PadCommand : uint8_t { Up, Down, Close };
void padCommand(PadCommand c);
bool box(int& x, int& y, int& w, int& h);

}  // namespace uagfx::win::myshopwin
