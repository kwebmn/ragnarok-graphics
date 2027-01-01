#include <windows.h>

#include <ddraw.h>

#include <string>

#include "core/process_exit.hpp"
#include "core/renderer_choice.hpp"
#include "win/game_screen_hook.hpp"
#include "win/sound_hook.hpp"
#include "win/context.hpp"
#include "win/crash.hpp"
#include "win/dx7/ddraw7.hpp"
#include "win/heap_check.hpp"
#include "win/log.hpp"
#include "win/map_entry_hook.hpp"
#include "win/packet_tap.hpp"
#include "win/pad_mount.hpp"
#include "win/roext.hpp"
#include "win/stall_watch.hpp"
#include "win/start_watch.hpp"
#include "win/startup.hpp"
#include "win/updates_hook.hpp"
#include "win/real_ddraw.hpp"
#include "win/window_mode.hpp"

namespace {

template <typename Fn>
Fn real(const char* name) {
    return reinterpret_cast<Fn>(reinterpret_cast<void*>(uagfx::win::realProc(name)));
}

bool g_uaroFailed = false;  // the uaRO renderer did not start: every later call goes to the other DirectDraw

// DirectDraw of the uaRO renderer. S_FALSE: Direct3D 12 would not start, the caller falls back.
HRESULT createUaro(REFIID iid, LPVOID* out, IUnknown* outer) {
    if (outer) return CLASS_E_NOAGGREGATION;
    uagfx::win::Guard guard;
    uagfx::win::Context& c = uagfx::win::Context::get();
    c.config = uagfx::win::startup().config;
    c.settingsChanged();
    uagfx::win::blackenGameWindow();  // before the renderer starts: its start takes a moment
    std::string error;
    if (!c.open(error)) {
        LOG_ERROR("the uaRO renderer could not start (%s): falling back to another DirectDraw", error.c_str());
        return S_FALSE;
    }
    const HRESULT hr = uagfx::dx7::createDirectDraw(iid, out);
    LOG_INFO("DirectDrawCreateEx = 0x%08lx (uaRO renderer)", static_cast<unsigned long>(hr));
    return hr;
}

}  // namespace

// The only DDRAW.dll import of uaRO.exe. ROExt inline-hooks it as soon as the game starts, so it begins
// with the hot-patch prologue (mov edi,edi / push ebp / mov ebp,esp) that hooks expect.
extern "C" __attribute__((ms_hook_prologue)) HRESULT WINAPI Proxy_DirectDrawCreateEx(GUID* guid, LPVOID* out,
                                                                                    REFIID iid, IUnknown* outer) {
    uagfx::win::startwatch::passed();  // 3.0.18-beta.223: the game came to its DirectDraw
    if (uagfx::win::startup().choice.renderer == uagfx::Renderer::Uaro && !g_uaroFailed) {
        const HRESULT hr = createUaro(iid, out, outer);
        if (hr != S_FALSE) return hr;
        g_uaroFailed = true;
    }
    using Fn = HRESULT(WINAPI*)(GUID*, LPVOID*, REFIID, IUnknown*);
    const Fn fn = real<Fn>("DirectDrawCreateEx");
    if (!fn) return E_FAIL;
    const HRESULT hr = fn(guid, out, iid, outer);
    LOG_INFO("DirectDrawCreateEx = 0x%08lx", static_cast<unsigned long>(hr));
    return hr;
}

extern "C" HRESULT WINAPI Proxy_DirectDrawCreate(GUID* guid, LPDIRECTDRAW* out, IUnknown* outer) {
    using Fn = HRESULT(WINAPI*)(GUID*, LPDIRECTDRAW*, IUnknown*);
    const Fn fn = real<Fn>("DirectDrawCreate");
    return fn ? fn(guid, out, outer) : E_FAIL;
}

extern "C" HRESULT WINAPI Proxy_DirectDrawCreateClipper(DWORD flags, LPDIRECTDRAWCLIPPER* out, IUnknown* outer) {
    using Fn = HRESULT(WINAPI*)(DWORD, LPDIRECTDRAWCLIPPER*, IUnknown*);
    const Fn fn = real<Fn>("DirectDrawCreateClipper");
    return fn ? fn(flags, out, outer) : E_FAIL;
}

extern "C" HRESULT WINAPI Proxy_DirectDrawEnumerateA(LPDDENUMCALLBACKA cb, LPVOID ctx) {
    using Fn = HRESULT(WINAPI*)(LPDDENUMCALLBACKA, LPVOID);
    const Fn fn = real<Fn>("DirectDrawEnumerateA");
    return fn ? fn(cb, ctx) : E_FAIL;
}

extern "C" HRESULT WINAPI Proxy_DirectDrawEnumerateW(LPDDENUMCALLBACKW cb, LPVOID ctx) {
    using Fn = HRESULT(WINAPI*)(LPDDENUMCALLBACKW, LPVOID);
    const Fn fn = real<Fn>("DirectDrawEnumerateW");
    return fn ? fn(cb, ctx) : E_FAIL;
}

extern "C" HRESULT WINAPI Proxy_DirectDrawEnumerateExA(LPDDENUMCALLBACKEXA cb, LPVOID ctx, DWORD flags) {
    using Fn = HRESULT(WINAPI*)(LPDDENUMCALLBACKEXA, LPVOID, DWORD);
    const Fn fn = real<Fn>("DirectDrawEnumerateExA");
    return fn ? fn(cb, ctx, flags) : E_FAIL;
}

extern "C" HRESULT WINAPI Proxy_DirectDrawEnumerateExW(LPDDENUMCALLBACKEXW cb, LPVOID ctx, DWORD flags) {
    using Fn = HRESULT(WINAPI*)(LPDDENUMCALLBACKEXW, LPVOID, DWORD);
    const Fn fn = real<Fn>("DirectDrawEnumerateExW");
    return fn ? fn(cb, ctx, flags) : E_FAIL;
}

extern "C" HRESULT WINAPI Proxy_DllCanUnloadNow() {
    using Fn = HRESULT(WINAPI*)();
    const Fn fn = real<Fn>("DllCanUnloadNow");
    return fn ? fn() : S_FALSE;
}

extern "C" HRESULT WINAPI Proxy_DllGetClassObject(REFCLSID clsid, REFIID iid, LPVOID* out) {
    using Fn = HRESULT(WINAPI*)(REFCLSID, REFIID, LPVOID*);
    const Fn fn = real<Fn>("DllGetClassObject");
    return fn ? fn(clsid, iid, out) : CLASS_E_CLASSNOTAVAILABLE;
}

// The private exports of ddraw.dll. The system's d3dim700.dll imports some of them, and dgVoodoo's D3DImm.dll
// looks them up at run time; both ask for "ddraw.dll" by name and get us, the first module of that name.
namespace {

template <typename Fn>
Fn loaded(const char* name) {
    return reinterpret_cast<Fn>(reinterpret_cast<void*>(uagfx::win::loadedProc(name)));
}

}  // namespace

extern "C" void WINAPI Proxy_AcquireDDThreadLock() {
    using Fn = void(WINAPI*)();
    if (const Fn fn = loaded<Fn>("AcquireDDThreadLock")) fn();
}

extern "C" void WINAPI Proxy_ReleaseDDThreadLock() {
    using Fn = void(WINAPI*)();
    if (const Fn fn = loaded<Fn>("ReleaseDDThreadLock")) fn();
}

extern "C" HRESULT WINAPI Proxy_CompleteCreateSysmemSurface(DWORD a) {
    using Fn = HRESULT(WINAPI*)(DWORD);
    const Fn fn = loaded<Fn>("CompleteCreateSysmemSurface");
    return fn ? fn(a) : E_FAIL;
}

extern "C" HRESULT WINAPI Proxy_D3DParseUnknownCommand(LPVOID command, LPVOID* next) {
    using Fn = HRESULT(WINAPI*)(LPVOID, LPVOID*);
    const Fn fn = loaded<Fn>("D3DParseUnknownCommand");
    return fn ? fn(command, next) : E_FAIL;
}

extern "C" HRESULT WINAPI Proxy_DDGetAttachedSurfaceLcl(DWORD a, DWORD b, DWORD c) {
    using Fn = HRESULT(WINAPI*)(DWORD, DWORD, DWORD);
    const Fn fn = loaded<Fn>("DDGetAttachedSurfaceLcl");
    return fn ? fn(a, b, c) : E_FAIL;
}

extern "C" HRESULT WINAPI Proxy_DDInternalLock(DWORD a, DWORD b) {
    using Fn = HRESULT(WINAPI*)(DWORD, DWORD);
    const Fn fn = loaded<Fn>("DDInternalLock");
    return fn ? fn(a, b) : E_FAIL;
}

extern "C" HRESULT WINAPI Proxy_DDInternalUnlock(DWORD a) {
    using Fn = HRESULT(WINAPI*)(DWORD);
    const Fn fn = loaded<Fn>("DDInternalUnlock");
    return fn ? fn(a) : E_FAIL;
}

extern "C" HRESULT WINAPI Proxy_DSoundHelp(DWORD a, DWORD b, DWORD c) {
    using Fn = HRESULT(WINAPI*)(DWORD, DWORD, DWORD);
    const Fn fn = loaded<Fn>("DSoundHelp");
    return fn ? fn(a, b, c) : E_FAIL;
}

extern "C" HRESULT WINAPI Proxy_GetDDSurfaceLocal(DWORD a, DWORD b, DWORD c) {
    using Fn = HRESULT(WINAPI*)(DWORD, DWORD, DWORD);
    const Fn fn = loaded<Fn>("GetDDSurfaceLocal");
    return fn ? fn(a, b, c) : E_FAIL;
}

extern "C" DWORD WINAPI Proxy_GetOLEThunkData(DWORD index) {
    using Fn = DWORD(WINAPI*)(DWORD);
    const Fn fn = loaded<Fn>("GetOLEThunkData");
    return fn ? fn(index) : 0;
}

extern "C" HRESULT WINAPI Proxy_GetSurfaceFromDC(HDC dc, LPDIRECTDRAWSURFACE7* out, DWORD c) {
    using Fn = HRESULT(WINAPI*)(HDC, LPDIRECTDRAWSURFACE7*, DWORD);
    const Fn fn = loaded<Fn>("GetSurfaceFromDC");
    return fn ? fn(dc, out, c) : E_FAIL;
}

extern "C" HRESULT WINAPI Proxy_RegisterSpecialCase(DWORD a, DWORD b, DWORD c, DWORD d) {
    using Fn = HRESULT(WINAPI*)(DWORD, DWORD, DWORD, DWORD);
    const Fn fn = loaded<Fn>("RegisterSpecialCase");
    return fn ? fn(a, b, c, d) : E_FAIL;
}

extern "C" HRESULT WINAPI Proxy_SetAppCompatData(DWORD a, DWORD b) {
    using Fn = HRESULT(WINAPI*)(DWORD, DWORD);
    const Fn fn = loaded<Fn>("SetAppCompatData");
    return fn ? fn(a, b) : E_FAIL;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        uagfx::win::startwatch::install();  // 3.0.18-beta.223: a start that never comes to the window told
        uagfx::win::installGameScreen();  // 3.0.17-beta.18: uaRO HD's screen from its file - two import slots only
        uagfx::win::installSoundHooks();  // 0.91: before the game opens its sound (its import slots only)
        uagfx::win::installPacketTap();   // 3.0.4-beta.3: the game's packets read (notifications)
        uagfx::win::mountPad();           // 2.9: uaRO Pad, before the game makes its DirectInput
        uagfx::win::installRoext();       // 3.0.1-beta.8: ROExt's work, before the game makes its window
        uagfx::win::installGameWindow();  // 3.0.29-beta.33: the window's making, whole (after installRoext)
        uagfx::win::installStallWatch();  // 3.0.11-beta.94: the game's loop's beats, after ROExt's hook
        uagfx::win::installWindowTrace(); // 3.0.11-beta.94: the game's own window placing told (3839x2159)
        uagfx::win::installUpdates();     // 3.0.2-beta.5: updates\'s GRFs, before the game reads its files
    }
    if (reason == DLL_PROCESS_DETACH) {
        if (reserved) {  // 3.0.24-beta.150: the process ends - its heaps told (the exit crashes R-2UHBNM, R-SES5EP)
            uagfx::win::crashHandlerProcessEnds();
            uagfx::win::logHeapCheck("the process ends", true);
        }
        uagfx::win::startwatch::atExit();  // 3.0.24-beta.141
        uagfx::win::logModulesAtExit();
        uagfx::win::mapEntryAtExit();  // 3.0.11-beta.148 (2.6.17): a quick restart holds its first selection
        uagfx::win::unmountPad();
    }
    return TRUE;
}

// 3.0.24-beta.150: ddraw.dll's entry (-Wl,--entry in CMakeLists) - the C runtime's DllMainCRTStartup in turn (it calls
// DllMain), but not its teardown when the process ends (core/process_exit): the driver's DllMain alone then, its static
// objects left to Windows. The game crashed in that teardown at its exit (R-2UHBNM .143, R-SES5EP .148).
extern "C" BOOL WINAPI DllMainCRTStartup(HANDLE dll, DWORD reason, LPVOID reserved);
extern "C" BOOL WINAPI uagfxEntry(HANDLE dll, DWORD reason, LPVOID reserved) {
    if (uagfx::processexit::runtimeTeardown(reason, reserved != nullptr))
        return DllMainCRTStartup(dll, reason, reserved);
    DllMain(static_cast<HINSTANCE>(dll), reason, reserved);
    LOG_INFO("exit: the process ends - the driver's static objects left to Windows, not freed one by one");
    return TRUE;
}
