#include "win/text_sizes_hook.hpp"

#include <windows.h>

#include <cstdio>

#include "core/text_sizes.hpp"
#include "win/iat.hpp"
#include "win/log.hpp"

namespace uagfx::win {

namespace {

using Measure = BOOL(WINAPI*)(HDC, LPCWSTR, int, LPSIZE);
Measure g_real = nullptr;
bool g_on = false;
DWORD g_thread = 0;  // the game's: the only one that uses what is kept
unsigned g_measured = 0, g_known = 0;

TextSizes& sizes() {
    static TextSizes* s = new TextSizes;  // never destroyed: the game measures till its last moment
    return *s;
}

// The game's memory DCs all have the default mapping and spacing, so that the font chosen in them says the rest.
__attribute__((force_align_arg_pointer)) BOOL WINAPI measure(HDC dc, LPCWSTR text, int letters, LPSIZE size) {
    if (!g_on || !size || GetCurrentThreadId() != g_thread) return g_real(dc, text, letters, size);
    const auto font = reinterpret_cast<uintptr_t>(GetCurrentObject(dc, OBJ_FONT));
    if (!font) return g_real(dc, text, letters, size);
    if (const TextSizes::Size* known = sizes().find(font, text, letters)) {
        ++g_known;
        size->cx = known->width;
        size->cy = known->height;
        return TRUE;
    }
    const BOOL ok = g_real(dc, text, letters, size);
    ++g_measured;
    if (ok) {
        try {  // an exception must not reach the game
            sizes().keep(font, text, letters, {int32_t(size->cx), int32_t(size->cy)});
        } catch (...) {
        }
    }
    return ok;
}

}  // namespace

bool installTextSizes() {
    if (g_real) return true;
    g_thread = GetCurrentThreadId();
    if (!hookImport("gdi32.dll", "GetTextExtentPoint32W", &measure, g_real)) {
        LOG_INFO("the game's words: measured each time (its import of GetTextExtentPoint32W was not found)");
        return false;
    }
    return true;
}

void setTextSizes(bool on) {
    if (!g_real || on == g_on) return;
    g_on = on;
    LOG_INFO("the game's words: %s", on ? "measured once ([debug] text_sizes)" : "measured each time (text_sizes = 0)");
}

std::string takeTextSizesCounts() {
    char line[96];
    std::snprintf(line, sizeof line, "the game's words measured %u (%u known)", g_measured, g_known);
    g_measured = g_known = 0;
    return line;
}

}  // namespace uagfx::win
