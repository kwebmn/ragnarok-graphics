#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "win/locks.hpp"

namespace uagfx::gpu {

// The game's files as the maps' reader (map_reading.hpp) takes them: the data folder first, then the archives DATA.INI
// lists, in their order (zips and GRFs) - each opened when first looked in and kept for the maps after. By several
// threads at once (3.0.27-beta.70, F167): one of them at an archive at a time, its bytes inflated by each itself
class MapFiles {
public:
    MapFiles();
    ~MapFiles();
    MapFiles(const MapFiles&) = delete;
    MapFiles& operator=(const MapFiles&) = delete;

    void of(const std::string& dir);  // a game's folder: its archives listed anew where it is another one
    // names as written or in lower case, by the game's alias table (3.0.24-beta.140: 06guild_01 -> guild_vs2's files)
    bool read(const std::string& given, std::vector<uint8_t>& out);
    // the same by the one name; `from`: where it was found - "the data folder" or an archive's name, "" nowhere
    void readWhole(const std::string& given, std::vector<uint8_t>& out, std::string& from);

private:
    struct Archive;
    static bool open(Archive& a);
    std::string dir_;
    std::vector<std::unique_ptr<Archive>> archives_;
    win::Lock lock_;  // at an archive
};

}  // namespace uagfx::gpu
