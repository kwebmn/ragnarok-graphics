#pragma once
#include <string>
#include <vector>

namespace uagfx::win::sharedfiles {

// 3.0.27-beta.14 (RO Classic+ ideas 13 and 11: «сохранить тему / раскладку и передать файлом»): the files saved from
// Alt+O and given to a friend, in a folder of the game's (layout::kUiThemes, kUiLayouts; core/shared_files) - by
// Windows' wide names (a file's name may be any letters; the game's folder in the system's code page)
std::vector<std::string> list(const char* folder);  // their names (UTF-8, «.txt»), the newest first, 12 at most
                                                    // (looked at each 2 s)
bool write(const char* folder, const std::string& name, const std::string& text);  // the folder made; listed anew
bool read(const char* folder, const std::string& name, std::string& text);         // 64 KB at most

}  // namespace uagfx::win::sharedfiles
