#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace uagfx::win::gamefiles {

// The game's files as uaRO.exe finds them (3.0.4-beta.7, from 2.0's map objects, gpu/map_world.cpp): the data folder
// first, then updates\'s GRFs (3.0.2-beta.5, none with [client] updates off), then DATA.INI's archives in the order
// of their numbers - each opened for reading alone when first looked in (2.3.1: the game holds them FILE_SHARE_READ).

bool readWhole(const std::string& path, std::vector<uint8_t>& out);  // a file whole, 64 MB at most; false empty
std::vector<std::string> archives(const std::string& gameDir);       // as the game looks in them
// 3.0.19-beta.44 (R-XHRKGN: 1.9 s stood still at the first wings): the GRFs' tables read and their names folded ahead,
// once a process, on a thread of its own (lowest priority, after the game's own start) - every Reader then shares them
void warmUp(const std::string& gameDir);

// "data\wav\se_prtbird_01.wav" from the data folder or the archives; `from` - where it was. One thread's.
class Reader {
public:
    explicit Reader(std::string gameDir);
    // 3.0.18-beta.71: the data folder and updates\'s GRFs alone (the admin's, not the game's big archives)
    Reader(std::string gameDir, bool updatesOnly);
    ~Reader();
    bool read(const std::string& entry, std::vector<uint8_t>& out, std::string* from = nullptr);
    // 3.0.24-beta.58 (the real horizon's cache key): its size once read, where read() finds it, without reading it
    bool sizeOf(const std::string& entry, uint64_t& size);
    // 3.0.24-beta.140: the name the game loads for `entry` - its alias table (data\resnametable.txt, core/res_names),
    // read once a process: "data\06guild_01.rsw" -> "data\guild_vs2.rsw"; else `entry` itself. read() and sizeOf()
    // go by it (not the updates-only readers)
    static std::string realName(const std::string& gameDir, const std::string& entry);

private:
    struct Archive;
    void list();               // the archives, listed when first needed
    bool opened(Archive& a);   // opened when first looked in
    std::string dir_;
    std::vector<std::unique_ptr<Archive>> archives_;
    bool listed_ = false;
    bool updatesOnly_ = false;
    bool aliases_ = true;  // false: the reader of the alias table itself
};

}  // namespace uagfx::win::gamefiles
