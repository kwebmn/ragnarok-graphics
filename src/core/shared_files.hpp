#pragma once
#include <string>

namespace uagfx::sharedfiles {

// 3.0.27-beta.14 (RO Classic+ ideas 13 and 11: «сохранить тему / раскладку и передать файлом»): the files a player
// saves from Alt+O and gives to a friend - uaro-graphics\ui\themes, uaro-graphics\ui\layouts (win/shared_files)
// «<word> YYYY-MM-DD HH-MM.txt»
std::string datedName(const std::string& word, int year, int month, int day, int hour, int minute);
bool ownTxt(const std::string& name);  // a file's own name in its folder, «.txt» (no folder or drive in it)

}  // namespace uagfx::sharedfiles
