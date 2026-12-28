#include "core/settings/game_key.hpp"

namespace uagfx::settings {
namespace {

char lower(char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; }

}  // namespace

std::optional<std::string> gameKeyTail(const char* path) {
    if (!path) return std::nullopt;
    for (const char* k = "software\\gravity soft\\ragnarok"; *k; ++k, ++path)
        if (lower(*path) != *k) return std::nullopt;
    if (*path && *path != '\\') return std::nullopt;
    return std::string(path);
}

std::string personalGameKey(bool wow64, const std::string& tail) {
    return std::string("Software\\Classes\\VirtualStore\\MACHINE\\SOFTWARE\\") + (wow64 ? "WOW6432Node\\" : "") +
           "Gravity Soft\\Ragnarok" + tail;
}

KeyWay gameKeyWay(bool virtualized, bool commonHasScreen, bool personalHasScreen) {
    if (virtualized || commonHasScreen) return KeyWay::Theirs;
    return personalHasScreen ? KeyWay::Personal : KeyWay::Unknown;
}

}  // namespace uagfx::settings
