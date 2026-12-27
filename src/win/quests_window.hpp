#pragma once
#include <windows.h>

#include "core/frame.hpp"

namespace uagfx::gpu {
class Renderer;
}

namespace uagfx::win::questswin {

// 3.0.27-beta.92 (the owner 27.12, the mock-up approved; R-ANHT38): «Квесты» - the quests the site follows for the
// character in three lists, the chosen one's step, its NPC and the way there (core/quest_log; the steps from the site,
// win/quest_progress_win) while [interface] quests is on. Opened by its icon on the character block, its key (Ctrl+U
// at first) or the pad's tile. A window of the common stack, drawn by uaUI. On the game's thread.
void frame(HWND game, bool on, double k, int targetWidth, int targetHeight);
bool isOpen();
void toggle(const char* why);

// For the stack (win/window_stack)
bool shown();
void draw(FrameRecord& record, gpu::Renderer& renderer);
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
bool box(int& x, int& y, int& w, int& h);
bool close();

}  // namespace uagfx::win::questswin
