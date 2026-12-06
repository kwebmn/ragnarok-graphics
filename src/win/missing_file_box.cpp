#include "win/missing_file_box.hpp"

#include <cstdint>
#include <set>
#include <string>

#include "core/missing_files.hpp"
#include "win/code_detour.hpp"
#include "win/code_page.hpp"
#include "win/log.hpp"

namespace uagfx::win::missingfilebox {
namespace {

// uaRO.exe's CRes load error (thiscall by the resources' vtables +0x14, from Get 0x5131F0 when a file loads under
// neither of its names: the resource, the name; «ResourceError : Can't find file %s» by MessageBox over the game, then
// ret 4) and its first instructions: push ebp; mov ebp, esp; sub esp, 0x100. Get holds the resources' lock round it.
constexpr uint32_t kLoadError = 0x512B30;
const uint8_t kLoadErrorCode[] = {0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x00, 0x01, 0x00, 0x00};

using LoadErrorFn = void(__attribute__((thiscall)) *)(uint32_t res, const char* name);
uintptr_t g_loadError = 0;

void __attribute__((thiscall)) loadError(uint32_t res, const char* name) {
    if (name && missingfiles::quiet(name)) {
        static std::set<std::string> told;
        if (told.size() < 50 && told.insert(name).second)
            LOG_INFO("files: «Can't find file %s» - a minimap's picture the client lacks: the game's box not shown (it "
                     "takes a blank picture, our minimap draws its «Схема»)", utf8Of(widened(name, 949)).c_str());
        return;
    }
    reinterpret_cast<LoadErrorFn>(g_loadError)(res, name);
}

}  // namespace

void install() {
    static bool done = false;
    if (done) return;
    done = true;
    const void* ours = reinterpret_cast<const void*>(&loadError);
    g_loadError = codedetour::detour(kLoadError, kLoadErrorCode, sizeof kLoadErrorCode, ours);
    LOG_INFO("files: the game's «Can't find file» box for a minimap's picture %s",
             g_loadError ? "not shown (caught)" : "as the game's (another build of uaRO.exe)");
}

}  // namespace uagfx::win::missingfilebox
