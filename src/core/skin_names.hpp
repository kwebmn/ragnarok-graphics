#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <string_view>

// 3.0.28-beta.46 (a town's first frame: a third of it in FindFirstFile): for each picture of its interface uaRO.exe
// asks whether the skin chosen has one of its own (FUN_004ef690: skin's folder + name, through every archive and then
// the disk) - every time a window is made, some hundred times at each entering of a map, the answers always the same.
// They are kept here till another skin is chosen.
namespace uagfx::skinnames {

constexpr uint32_t kLookup = 0x4EF690;  // thiscall: the name; the skin's path or the name itself
constexpr uint8_t kLookupBytes[8] = {0x55, 0x8B, 0xEC, 0xA1, 0x60, 0xB5, 0x74, 0x00};
constexpr uint32_t kReady = 0x74B560;   // 0: the lookup gives the name back unasked
constexpr uint32_t kPath = 0x74AC7C;    // where it writes the skin's path it returns
constexpr uint32_t kSkinAt = 0xAC;      // in the object: the skin's folder, char* (0: none)
constexpr size_t kLongest = 127;        // the game's own names' room

enum class Known : uint8_t { No, Absent, Found };

class Names {
public:
    // What is kept of the name under this skin; Found: path is the skin's file. Another skin: all forgotten
    Known find(std::string_view skin, std::string_view name, const std::string*& path);
    void keep(std::string_view name, std::string_view path);  // path "": the skin has none. Under find's skin
    size_t size() const { return names_.size(); }
    static constexpr size_t kMost = 8192;  // the game's interface has some thousands; past them asked as before

private:
    std::string skin_;
    std::map<std::string, std::string, std::less<>> names_;
};

}  // namespace uagfx::skinnames
