#include "win/skin_names_hook.hpp"

#include <windows.h>

#include <cstring>
#include <new>

#include "core/skin_names.hpp"
#include "win/code_detour.hpp"
#include "win/log.hpp"

namespace uagfx::win {
namespace {

using LookupFn = const char*(__attribute__((thiscall)) *)(void* self, const char* name);
uintptr_t g_lookup = 0;
DWORD g_thread = 0;

skinnames::Names& names() {
    static skinnames::Names* n = new skinnames::Names;  // the game's exit calls no destructor of it
    return *n;
}

const char* __attribute__((thiscall, force_align_arg_pointer)) lookup(void* self, const char* name) {
    const LookupFn game = reinterpret_cast<LookupFn>(g_lookup);
    char* const buffer = reinterpret_cast<char*>(uintptr_t(skinnames::kPath));
    if (!name || name == buffer || GetCurrentThreadId() != g_thread ||
        !*reinterpret_cast<volatile uint32_t*>(uintptr_t(skinnames::kReady)))
        return game(self, name);
    const char* skin = *reinterpret_cast<const char* const*>(static_cast<const uint8_t*>(self) + skinnames::kSkinAt);
    try {
        const std::string* path = nullptr;
        switch (names().find(skin ? skin : "", name, path)) {
            case skinnames::Known::Absent: return name;
            case skinnames::Known::Found:
                std::memcpy(buffer, path->c_str(), path->size() + 1);
                return buffer;
            case skinnames::Known::No: break;
        }
    } catch (const std::bad_alloc&) {
        return game(self, name);
    }
    const char* const answer = game(self, name);
    try {
        if (answer == name) names().keep(name, "");
        else if (answer == buffer) names().keep(name, buffer);
    } catch (const std::bad_alloc&) {
    }
    return answer;
}

}  // namespace

void installSkinNames() {
    static bool done = false;
    if (done) return;
    done = true;
    g_thread = GetCurrentThreadId();
    g_lookup = codedetour::detour(skinnames::kLookup, skinnames::kLookupBytes, sizeof skinnames::kLookupBytes,
                                  reinterpret_cast<const void*>(&lookup));
    LOG_INFO("skin: %s", g_lookup ? "which of the interface's pictures the skin has is asked once each"
                                  : "its pictures looked for each time - another build of uaRO.exe");
}

}  // namespace uagfx::win
