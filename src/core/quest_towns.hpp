#pragma once
#include <string>

#include "core/settings/strings.hpp"

namespace uagfx::questlog {

// 3.0.27-beta.93: «Не начато» of «Квесты» by towns - the site follows two hundred quests now. A map's town by its
// code's beginning: its houses, its guilds, its caves and the fields named after it.
int townOf(const std::string& map);  // a place in the table; towns() - 1: «Other places»
int towns();
const char* townName(int town, settings::Lang l);

}  // namespace uagfx::questlog
