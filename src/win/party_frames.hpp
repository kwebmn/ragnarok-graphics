#pragma once
#include <windows.h>

#include <cstdint>

namespace uagfx::win::partyframeswin {

// 3.0.27-beta.13 (RO Classic+ idea 16; core/party_frames): [interface] party_frames - a party member's own frame
// anywhere on the screen, for the healers: a right press on its row in the party's panel (win/party_panel) puts it
// out, again takes it back; up to 8. Each frame an RmlUi document of its own (passive: its mouse here) - its face,
// name, class and level, HP bar with its numbers, buffs with their time as the panel shows them; a press on it as on
// its row (the skill waited for cast on it, else the way to it), a press moved drags it (kept while the game runs),
// a right press or its cross takes it back. On the game's thread.
bool on();
bool any();  // a frame out: the panel reads its members while its own cross hides it
void toggle(uint32_t account);
uint32_t puts();  // frames put out since the start - the key hint's «learned»
void frame(HWND game, bool on, double k, int targetWidth, int targetHeight);
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);

}  // namespace uagfx::win::partyframeswin
