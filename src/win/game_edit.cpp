#include "win/game_edit.hpp"

#include <algorithm>

#include "win/code_page.hpp"
#include "win/game_memory.hpp"

namespace uagfx::win::gameedit {
namespace {
constexpr uint32_t kGetText = 0x443300, kLength = 0x88, kCaret = 0x4C, kAnchor = 0x48, kMost = 255;
constexpr uint32_t kSetTextSlot = 0x98;  // in its class's table: each class of fields has its own (R-U5M8GQ)
using GetTextFn = const char*(__attribute__((thiscall)) *)(uint32_t edit);
using SetTextFn = void(__attribute__((thiscall)) *)(uint32_t edit, const char* text);
}  // namespace

std::string raw(uint32_t edit) {
    if (!edit) return {};
    const char* words = reinterpret_cast<GetTextFn>(uintptr_t(kGetText))(edit);  // first: it renews the length too
    std::string s(std::min(read32(edit + kLength), kMost), '\0');
    if (!words || s.empty() || !readGame(uint32_t(reinterpret_cast<uintptr_t>(words)), &s[0], s.size())) return {};
    return s.substr(0, s.find('\0'));
}

gamefield::Field read(uint32_t edit, unsigned codePage) {
    const std::string words = raw(edit);
    return gamefield::shown(words, read32(edit + kCaret), read32(edit + kAnchor),
                            [codePage](const std::string& s) { return utf8Of(widened(s, codePage)); });
}

gamefield::Field hidden(uint32_t edit, const char* star) {
    const size_t letters = raw(edit).size();
    return gamefield::stars(letters, read32(edit + kCaret), read32(edit + kAnchor), star);
}

void set(uint32_t edit, const std::string& text) {
    const uint32_t fn = edit ? read32(read32(edit) + kSetTextSlot) : 0;
    if (fn) reinterpret_cast<SetTextFn>(uintptr_t(fn))(edit, text.c_str());
}

}  // namespace uagfx::win::gameedit
