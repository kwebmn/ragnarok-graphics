#include "win/game_screen_hook.hpp"

#include <windows.h>

#include <cstring>
#include <optional>
#include <string>

#include "core/config.hpp"
#include "core/layout.hpp"
#include "core/settings/game_key.hpp"
#include "core/settings/game_screen.hpp"
#include "win/iat.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"

namespace uagfx::win {
namespace {

using settings::GameScreen;
using settings::RegValue;

decltype(&RegQueryValueExA) g_query = nullptr;
decltype(&RegSetValueExA) g_set = nullptr;
decltype(&RegOpenKeyExA) g_open = nullptr;
decltype(&RegCreateKeyExA) g_create = nullptr;
settings::KeyWay g_way = settings::KeyWay::Unknown;  // 3.0.28-beta.9: under g_lock
bool g_wow64 = false;
CRITICAL_SECTION g_lock;
bool g_read = false;
std::optional<GameScreen> g_screen;
bool g_window = false;  // 3.0.29-beta.43: [display] mode = window - the game told a window too (toldScreen)
int g_answered = 0, g_taken = 0;
volatile LONG g_fullScreen = -1;  // 3.0.22-beta.6: ISFULLSCREENMODE as the game read it

// 3.0.22-beta.6: the game's read of ISFULLSCREENMODE noted, whoever answered it
void noteMode(LPCSTR name, LONG result, const DWORD* type, const BYTE* data, const DWORD* size) {
    if (result != ERROR_SUCCESS || !name || !data || !size || *size < 4 || lstrcmpiA(name, "ISFULLSCREENMODE") != 0)
        return;
    if (type && *type != REG_DWORD) return;
    DWORD v = 0;
    std::memcpy(&v, data, 4);
    InterlockedExchange(&g_fullScreen, v ? 1 : 0);
}

std::string file() { return layout::join(gameDir(), layout::kGameScreen); }

// Under g_lock: the file read once (outside DllMain - the game's first query)
const std::optional<GameScreen>& screen() {
    if (!g_read) {
        g_read = true;
        std::string text;
        if (readTextFile(file(), text)) g_screen = settings::parseGameScreen(text);
        if (g_screen && readTextFile(ourFile(layout::File::Ini), text))
            g_window = parseConfig(text).mode == DisplayMode::Window;
    }
    return g_screen;
}

LONG WINAPI queryHook(HKEY key, LPCSTR name, LPDWORD reserved, LPDWORD type, LPBYTE data, LPDWORD size) {
    RegValue v;
    bool ours = false;
    if (name) {
        EnterCriticalSection(&g_lock);
        ours = screen() && settings::screenValue(settings::toldScreen(*g_screen, g_window), name, v);
        if (ours) ++g_answered;
        LeaveCriticalSection(&g_lock);
    }
    if (!ours) {
        const LONG r = g_query(key, name, reserved, type, data, size);
        noteMode(name, r, type, data, size);
        return r;
    }
    const std::string bytes = v.isSz() ? v.text + std::string(1, '\0') : std::string(v.bytes.begin(), v.bytes.end());
    const DWORD need = DWORD(bytes.size());
    if (type) *type = v.type;
    if (!data) {
        if (size) *size = need;
        return ERROR_SUCCESS;
    }
    if (!size) return ERROR_INVALID_PARAMETER;
    if (*size < need) {
        *size = need;
        return ERROR_MORE_DATA;
    }
    std::memcpy(data, bytes.data(), need);
    *size = need;
    noteMode(name, ERROR_SUCCESS, type, data, size);
    return ERROR_SUCCESS;
}

LONG WINAPI setHook(HKEY key, LPCSTR name, DWORD reserved, DWORD type, const BYTE* data, DWORD size) {
    if (name && data) {
        RegValue v;
        v.type = type;
        const char* text = reinterpret_cast<const char*>(data);
        if (type == REG_SZ)
            v = RegValue::sz(std::string(text, strnlen(text, size)));
        else
            v.bytes.assign(data, data + size);
        EnterCriticalSection(&g_lock);
        bool taken = false;
        if (screen()) {
            GameScreen s = *g_screen;
            if (settings::takeScreenWrite(s, name, v, g_window)) {
                taken = true;
                ++g_taken;
                if (s.width != g_screen->width || s.height != g_screen->height ||
                    s.fullscreen != g_screen->fullscreen) {
                    g_screen = s;
                    writeFileAtomic(file(), settings::gameScreenText(s));
                }
            }
        }
        LeaveCriticalSection(&g_lock);
        if (taken) return ERROR_SUCCESS;
    }
    return g_set(key, name, reserved, type, data, size);
}

// uaRO.exe's own advapi32 (this module does not import it)
template <typename Fn>
Fn advapi(const char* name) {
    const HMODULE m = GetModuleHandleA("advapi32.dll");
    return m ? reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(m, name))) : nullptr;
}

// 3.0.28-beta.9 (core/settings/game_key): Windows itself leads this process to the player's own copy
bool virtualized() {
    const auto openToken = advapi<decltype(&OpenProcessToken)>("OpenProcessToken");
    const auto information = advapi<decltype(&GetTokenInformation)>("GetTokenInformation");
    HANDLE token = nullptr;
    // not known: nothing changed
    if (!openToken || !information || !openToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return true;
    DWORD on = 0, got = 0;
    const BOOL ok = information(token, TokenVirtualizationEnabled, &on, sizeof on, &got);
    CloseHandle(token);
    return !ok || on != 0;
}

bool hasScreen(HKEY root, const char* path, REGSAM view) {
    const auto close = advapi<decltype(&RegCloseKey)>("RegCloseKey");
    HKEY key = nullptr;
    if (!g_query || !close || g_open(root, path, 0, KEY_QUERY_VALUE | view, &key) != ERROR_SUCCESS) return false;
    const bool has = g_query(key, "ISFULLSCREENMODE", nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
    close(key);
    return has;
}

// The player's own copy's path when the game is to be led there, "" as it asks
std::string ledTo(HKEY root, LPCSTR path) {
    if (root != HKEY_LOCAL_MACHINE || !g_open) return "";
    const std::optional<std::string> tail = settings::gameKeyTail(path);
    if (!tail) return "";
    EnterCriticalSection(&g_lock);
    if (g_way == settings::KeyWay::Unknown) {
        BOOL w = FALSE;
        g_wow64 = IsWow64Process(GetCurrentProcess(), &w) && w;
        const bool byWindows = virtualized();
        g_way = settings::gameKeyWay(
            byWindows, !byWindows && hasScreen(HKEY_LOCAL_MACHINE, "Software\\Gravity Soft\\Ragnarok", 0),
            !byWindows && hasScreen(HKEY_CURRENT_USER, settings::personalGameKey(g_wow64, "").c_str(),
                                    KEY_WOW64_64KEY));
    }
    const bool led = g_way == settings::KeyWay::Personal;
    LeaveCriticalSection(&g_lock);
    return led ? settings::personalGameKey(g_wow64, *tail) : "";
}

LONG WINAPI openHook(HKEY root, LPCSTR path, DWORD options, REGSAM access, PHKEY out) {
    const std::string own = ledTo(root, path);
    if (own.empty()) return g_open(root, path, options, access, out);
    return g_open(HKEY_CURRENT_USER, own.c_str(), options, access | KEY_WOW64_64KEY, out);
}

LONG WINAPI createHook(HKEY root, LPCSTR path, DWORD reserved, LPSTR kind, DWORD options, REGSAM access,
                       const LPSECURITY_ATTRIBUTES security, PHKEY out, LPDWORD made) {
    const std::string own = ledTo(root, path);
    if (own.empty()) return g_create(root, path, reserved, kind, options, access, security, out, made);
    return g_create(HKEY_CURRENT_USER, own.c_str(), reserved, kind, options, access | KEY_WOW64_64KEY, security, out,
                    made);
}

}  // namespace

int gameFullScreen() { return int(InterlockedCompareExchange(&g_fullScreen, -1, -1)); }

void installGameScreen() {
    InitializeCriticalSection(&g_lock);
    hookImport("advapi32.dll", "RegQueryValueExA", &queryHook, g_query);
    hookImport("advapi32.dll", "RegSetValueExA", &setHook, g_set);
    hookImport("advapi32.dll", "RegOpenKeyExA", &openHook, g_open);
    hookImport("advapi32.dll", "RegCreateKeyExA", &createHook, g_create);
}

void tellGameScreen() {
    EnterCriticalSection(&g_lock);
    const std::optional<GameScreen> s = g_read ? g_screen : std::nullopt;
    const bool read = g_read;
    const int answered = g_answered;
    const bool window = g_window && s && s->fullscreen;
    const bool led = g_way == settings::KeyWay::Personal;
    LeaveCriticalSection(&g_lock);
    if (led)
        LOG_INFO("game key: an administrator's full rights or UAC off - Windows does not give the game the player's "
                 "own settings, the driver does");
    if (!g_query)
        LOG_INFO("game screen: the registry's (uaRO.exe's RegQueryValueExA not found)");
    else if (!read || !s)
        LOG_INFO("game screen: the registry's (no %s)", layout::kGameScreen);
    else
        LOG_INFO("game screen: uaRO HD's own - %ux%u, %s (%s; %d of the game's reads answered), the shared registry "
                 "key left to the old client", s->width, s->height,
                 window          ? "a window by [display] mode = window, full screen in the launcher"
                 : s->fullscreen ? "full screen"
                                 : "a window",
                 layout::kGameScreen, answered);
}

}  // namespace uagfx::win
