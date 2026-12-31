#include "core/macro_card.hpp"

namespace uagfx::macrocard {

std::string keyName(int i) { return "Alt+" + std::to_string((i + 1) % 10); }

}  // namespace uagfx::macrocard
