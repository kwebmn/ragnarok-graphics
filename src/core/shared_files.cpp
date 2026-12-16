#include "core/shared_files.hpp"

#include <cctype>
#include <cstdio>

namespace uagfx::sharedfiles {

std::string datedName(const std::string& word, int year, int month, int day, int hour, int minute) {
    char b[40];
    std::snprintf(b, sizeof b, " %04d-%02d-%02d %02d-%02d.txt", year, month, day, hour, minute);
    return word + b;
}

bool ownTxt(const std::string& name) {
    if (name.size() < 5 || name.find_first_of("\\/:") != std::string::npos) return false;
    std::string end = name.substr(name.size() - 4);
    for (char& c : end) c = char(std::tolower(static_cast<unsigned char>(c)));
    return end == ".txt";
}

}  // namespace uagfx::sharedfiles
