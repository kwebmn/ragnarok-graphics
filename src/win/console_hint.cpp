#include "win/console_hint.hpp"

#include <windows.h>

#include <cstdint>
#include <string>

#include "core/layout.hpp"
#include "core/settings/strings.hpp"
#include "win/game_camera.hpp"
#include "win/game_wnd.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/real_ddraw.hpp"

namespace uagfx::win::consolehint {
namespace {

constexpr int kLineColour = 0x64FFFF;
constexpr ULONGLONG kAfterMs = 5000;

struct State {
    bool checked = false, done = false;
    ULONGLONG mapAt = 0;
};

State& state() {
    static State s;
    return s;
}

}  // namespace

void frame(unsigned codePage) {
    State& s = state();
    if (s.done) return;
    const std::string flag = gameDir() + "\\" + layout::kSettingsHint;
    if (!s.checked) {
        s.checked = true;
        if (GetFileAttributesA(flag.c_str()) != INVALID_FILE_ATTRIBUTES) {
            s.done = true;
            return;
        }
    }
    if (!inGameWorld() || readGameMap().empty()) {
        s.mapAt = 0;
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (!s.mapAt) s.mapAt = now;
    if (now - s.mapAt < kAfterMs) return;
    s.done = true;
    gamewnd::chatOurs(settings::tr(language(), settings::Text::ConsoleHintLine), kLineColour, codePage);
    writeFileAtomic(flag, std::string("shown\r\n"));
    LOG_INFO("settings hint: «Alt+O» told in the chat once");
}

}  // namespace uagfx::win::consolehint
