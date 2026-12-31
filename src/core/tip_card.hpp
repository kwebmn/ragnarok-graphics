#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace uagfx::tipcard {

// 3.0.11-beta.204 (the tester's third list: «Tip of the Day» left in the game's old look): the game's tip window (UI
// window 0x26 at g_windowMgr + 0x13C, made on the first map of a start when its «Display at startup» is set) as a
// card in style A at the screen's middle - the tip's words, its number of all, «Назад», «Далі», «Закрити» and the
// game's own start box, each pressing the game's (its SendMsg's message 6). The parts that need no Windows; the window
// win/tip_window.

// tipOfTheday.txt's lines of one tip (between its '#' lines) as paragraphs: the first one's «*» off, each line's
// spaces at its ends, the empty ones out
std::vector<std::string> paragraphs(const std::vector<std::string>& lines);
std::string counter(int number, int count);  // «3 / 42»; "" with no tips

enum class Part : uint8_t { None, Back, Next, Close, Startup };
int gameButton(Part p);  // the game's window's own: 0xB4 back, 0x98 next, 0x87 close, 0x93 the box; 0 none

}  // namespace uagfx::tipcard
