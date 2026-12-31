#include "win/detail_window.hpp"

#include <windows.h>

#include <cstdint>

#include "win/game_memory.hpp"
#include "win/game_wnd.hpp"
#include "win/log.hpp"

namespace uagfx::win::detailwin {
namespace {

constexpr gamewnd::Known kDetail{gamewnd::kManager + 0x168, 0x698798};  // uaRO.exe's detail window, its number
constexpr int kDetailWindow = 0x39;

bool g_on = false;
bool g_ask = false;
int g_told = 0;

}  // namespace

void frame(bool on) {
    if (on != g_on) LOG_INFO("detail: [interface] detail_console = %d", on ? 1 : 0);
    g_on = on;
}

void beforeGameDraw() {
    if (!g_on) return;
    const uint32_t w = kDetail.now();
    if (!w) return;
    write32(w + gamewnd::kShown, 0);
    gamewnd::remove(kDetailWindow);
    // 3.0.21-beta.7: the real settings are «Налаштування»'s (the console is the laboratory: trials, diagnostics) -
    // asked for here, opened by the present (takeAsk), where the menu's «Налаштування» opens it
    g_ask = true;
    if (g_told++ < 20) LOG_INFO("detail: the game's detail window (Alt+D) closed - «Налаштування» instead");
}

bool takeAsk() {
    const bool asked = g_ask;
    g_ask = false;
    return asked;
}

}  // namespace uagfx::win::detailwin
