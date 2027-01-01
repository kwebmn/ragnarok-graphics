#pragma once
#include <windows.h>

#include <string>

#include "core/settings/lang.hpp"

namespace uagfx::win {

// 3.0.11-beta.174: the driver's words' language now - the start's (win/startup) until the player picks another on
// the login screen or in the settings app ([utility] language, read live); a change draws our parts again, the game's
// own texts stay as they are
settings::Lang language();
void setLanguage(settings::Lang l);

// The system's DirectDraw: where the calls go when the uaRO renderer is not used, and its fallback (2.2: dgVoodoo is
// gone). Loaded on the first call that needs it, never in DllMain (no LoadLibrary under the loader lock).
HMODULE realModule();
FARPROC realProc(const char* name);  // nullptr when the module or the function is missing
// The same, but never starts loading: for the private exports that d3dim700.dll calls
// while the real DirectDraw is being set up. nullptr until something has loaded it.
FARPROC loadedProc(const char* name);
// Called from DllMain on DLL_PROCESS_DETACH: which DirectDraw modules the game ended up with.
void logModulesAtExit();
// 2.13: Ctrl+Shift+F10 - uaro-graphics.exe --report "<shot>" --map <map>: «Нове звернення» over the game, with the
// screenshot the press took (written by the renderer a frame later: the app waits for it)
// 3.0.24-beta.3: `note` - the new report's words to begin with ("" none)
void startReport(const std::string& shot, const std::string& map, const std::string& note = "");
// 3.0.24-beta.3: «Перевіряємо зараз»'s «Працює ✓» - the mark in `file` sent by the settings app, no window
bool startCheckReport(const std::string& file);
void startAnswer(const std::string& code);  // 3.0.9-beta.4: uaro-graphics.exe --answer R-XXXXXX
// 3.0.5-beta.6: «Тест графіки»'s result (its table in `file`) sent by the settings app without a window
// (uaro-graphics.exe --test-report, app/test_report); false when it could not start
bool startTestReport(const std::string& file);
// 3.0.20-beta.60: uaro-graphics.exe --net-report "<file>" - a lost connection's trail sent by the settings app, no
// window (app/report_send sendNetReport); false: the app is not there
bool startNetReport(const std::string& file);

}  // namespace uagfx::win
