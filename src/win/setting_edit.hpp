#pragma once
#include <string>
#include <vector>

#include "core/config_choices.hpp"
#include "core/settings/choice_presets.hpp"

namespace uagfx::win::settingedit {

// 3.0.18-beta.122 (the concept «Ігровий інтерфейс»: «Налаштування» beside the console): a setting of uaro-graphics.ini
// written as the console writes it - `key` ("interface.buffs") to `token`; an effect's own switch or the effects' mode
// while a set decides them - the set made the player's own first (in the same write). False: not written (the same
// already, not a key of the schema, the file not writable)
bool set(const std::string& iniPath, const Config& config, const std::string& key, const std::string& token);
// 3.0.21-beta.4: Direct3D 12 draws the game now (many rows need it: core/settings/catalogue)
bool direct3d12();
// One of «Як виглядає гра»'s choices - its variant's keys written (3.0.21-beta.7: «Налаштування» is no key of a
// look, so the window choosing one stays without a list of keys to keep)
bool setLook(const std::string& iniPath, settings::presets::Choice c, int variant);
// 3.0.24-beta.19 (the themes): «свій колір» - [interface] accent = own and accent_colour = `hex` ("#RRGGBB") together
bool setOwnAccent(const std::string& iniPath, const std::string& hex);
// 3.0.27-beta.14 (RO Classic+ idea 13): a part's own colour - [interface] colour_<role> = #RRGGBB and own_colours on
// with it; "auto": the theme's colour again
bool setOwnColour(const std::string& iniPath, const std::string& role, const std::string& hex);
// The settings as the console shows them - each effect's switch as the set has it (the AI pictures as the file says)
Config shown(const Config& c);

}  // namespace uagfx::win::settingedit
