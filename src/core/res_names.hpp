#pragma once

#include <cstddef>
#include <string>
#include <unordered_map>

namespace uagfx::resnames {

// uaRO.exe's own alias table (data\resnametable.txt, its "ResNameTable.txt"): "06guild_01.rsw#guild_vs2.rsw#" - the
// game loads the second name for the first. The client's table has 253 maps so (196 of them on the server in 5.12: the
// PvP and guild rooms, lhz_airport, the 23 maps back on 30.11 ...) and 248 minimap pictures, named under data\texture\.
// 3.0.24-beta.140: the driver's own readers ask it as the game does - before 0 of those maps' files were found.
class Table {
public:
    void parse(const std::string& text);  // the file's bytes (CP949); "//" notes and broken lines skipped
    size_t size() const { return names_.size(); }
    // "data\06guild_01.rsw" -> "data\guild_vs2.rsw"; a picture by its name under data\texture\; empty: no alias
    std::string real(const std::string& entry) const;

private:
    std::unordered_map<std::string, std::string> names_;  // the alias by updates::lookupKey -> the name it stands for
};

}  // namespace uagfx::resnames
