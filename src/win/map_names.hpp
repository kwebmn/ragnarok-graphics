#pragma once
#include <map>
#include <string>

namespace uagfx::win {

// The client's names of its maps by their codes (data\mapnametable.txt, core/reference_index mapNames), read once at
// the first ask; empty when there is no such file. On the game's thread.
const std::map<std::string, std::string>& mapNames();

}  // namespace uagfx::win
