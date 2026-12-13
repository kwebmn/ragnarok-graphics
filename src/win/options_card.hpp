#pragma once
#include <windows.h>

#include <string>

#include "core/config.hpp"

#include <cstdint>

#include "core/frame.hpp"

namespace uagfx::gpu {
class Renderer;
}

namespace uagfx::win::optionscardwin {

// 3.0.11-beta.162 (task 8 of the remaining windows: the game's options): [interface] options - the game's options
// window (Alt+O; UI window 0xD at g_windowMgr + 0x98, class 0x698830, SendMsg FUN_00473dd0) as a card
// (core/options_card): the switches as the game keeps them (the sounds 0x6B8320, the music off 0x772D28, the attack's,
// the skills', the things' snap 0x77196C / 0x771968 / 0x771960, opaque windows 0x77195C), the volumes the window's
// (+0x74 the music, +0x70 the sounds); a switch pressed as its own checkbox does (6 / 0x93 with its new state, then
// the window's 0x3c refresh), a volume as its slider (message 8 by the step), ✕ its close (6 / 0x87); the game's
// window hidden (its shown flag 0). On the game's thread.
void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight);
void draw(FrameRecord& record, gpu::Renderer& renderer);
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
bool shown();
bool close();  // Esc: its close
void beforeGameDraw();
enum class PadCommand : uint8_t { Up, Down, Left, Right, Press, Close };
void padCommand(PadCommand c);
bool box(int& x, int& y, int& w, int& h);

// 3.0.18-beta.122 (the concept «Ігровий інтерфейс»: «Налаштування» in place of Alt+O): the config it shows and the file
// it writes (each frame); true once after it wrote the file (read it again); its window opened (the game's own made,
// as Alt+O) or closed - false while [interface] options is off
void setSettings(const Config* config, const std::string& iniPath);
bool takeChanged();
bool toggleOpen(const char* why);
// 3.0.21-beta.7: the console is the laboratory alone - what it gave a player is here. available(): «Налаштування»
// can be opened now (its switch on, the character in the world); open(): opened, left open when it is (false: not
// available); takeLayoutAsk(): «Розмістити інтерфейс» of its foot pressed (the window closed with it) - true once
bool available();
bool open(const char* why);
// 3.0.26-beta.16: opened in the full mode at the entry and group of the row `key` («interface.chat_voice»: the chat's
// voice bar «модель не скачана»), scrolled to it; false: not available
bool openAt(const std::string& key, const char* why);
bool takeLayoutAsk();

}  // namespace uagfx::win::optionscardwin
