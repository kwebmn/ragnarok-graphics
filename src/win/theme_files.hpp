#pragma once
#include <string>
#include <vector>

#include "core/config_choices.hpp"

namespace uagfx::win::themefiles {

// 3.0.27-beta.14 (RO Classic+ idea 13: «сохранить тему и передать файлом»): the themes' files in
// uaro-graphics\ui\themes (core/theme_colours) - saved from Alt+O, a friend's file put there taken the same way
std::vector<std::string> list();  // their names (UTF-8, «.txt»), the newest first, 12 at most (looked at each 2 s)
// The look worn now (the tone, the accent, the own colours while they are on) into a new file, and [interface]
// theme_file = its name: the name, "" when it could not be written
std::string save(const std::string& iniPath, const Config& c);
// The file's tone, accent and colours into uaro-graphics.ini ([interface] own_colours on, theme_file = its name);
// false: not read or not written. `bad`: its first line not understood (the rest taken)
bool take(const std::string& iniPath, const std::string& name, std::string& bad);

}  // namespace uagfx::win::themefiles
