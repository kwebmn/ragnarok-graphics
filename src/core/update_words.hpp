#pragma once
#include <string>

#include "core/settings/strings.hpp"

namespace uagfx::update {

// 3.0.28-beta.36: why an update, a download or the client's files did not go, in the player's language - the log keeps
// the English words as they are. A reason not known here comes back as it is. It stands inside a sentence: no capital,
// no full stop.
std::string words(settings::Lang l, const std::string& error);

}  // namespace uagfx::update
