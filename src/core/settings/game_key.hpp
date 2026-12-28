#pragma once
#include <optional>
#include <string>

namespace uagfx::settings {

// 3.0.28-beta.9 (the owner's Windows Server, the game with an administrator's full rights): uaRO.exe opens its settings
// in HKEY_LOCAL_MACHINE\Software\Gravity Soft\Ragnarok. Windows gives a program without such rights the player's own
// copy there (UAC's virtualization, HKEY_CURRENT_USER\Software\Classes\VirtualStore) - the one the settings app writes.
// With full rights or UAC off it does not: no key, and uaRO.exe starts Setup.exe over and over, no window. The driver
// then leads the game to that copy itself (win/game_screen_hook).

// The part of a path under HKEY_LOCAL_MACHINE after the game's key: "" the key itself, "\\Shortcut" one in it; nullopt
// another key
std::optional<std::string> gameKeyTail(const char* path);
// The player's own copy, under HKEY_CURRENT_USER
std::string personalGameKey(bool wow64, const std::string& tail);

enum class KeyWay {
    Theirs,   // as the game asks: Windows does it, or the common key has the game's settings
    Personal, // led to the player's own copy
    Unknown   // neither copy there yet (the settings app never started): asked again at the next opening
};
KeyWay gameKeyWay(bool virtualized, bool commonHasScreen, bool personalHasScreen);

}  // namespace uagfx::settings
