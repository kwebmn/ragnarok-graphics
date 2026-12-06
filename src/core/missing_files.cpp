#include "core/missing_files.hpp"

#include <string>

namespace uagfx::missingfiles {
namespace {

const std::string kUi = "\xC0\xAF\xC0\xFA\xC0\xCE\xC5\xCD\xC6\xE4\xC0\xCC\xBD\xBA";  // 유저인터페이스

// its ASCII letters small, '/' as '\' (cp949's second bytes never '\' - its names split at it safely)
std::string folded(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        if (c == '/') c = '\\';
        else if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    }
    return out;
}

}  // namespace

bool quiet(std::string_view name) {
    std::string n = folded(name);
    const std::string texture = "data\\texture\\", folder = kUi + "\\map\\", bmp = ".bmp";
    if (n.compare(0, texture.size(), texture) == 0) n.erase(0, texture.size());
    if (n.size() <= folder.size() + bmp.size() || n.compare(0, folder.size(), folder) != 0) return false;
    if (n.compare(n.size() - bmp.size(), bmp.size(), bmp) != 0) return false;
    return n.find('\\', folder.size()) == std::string::npos;  // the folder's own file, not one deeper
}

}  // namespace uagfx::missingfiles
