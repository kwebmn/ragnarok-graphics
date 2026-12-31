#pragma once
#include "win/things_window.hpp"

namespace uagfx::win::cartwin {

// 3.0.11-beta.154 (task 4 of the remaining windows, the merchant's): [interface] cart - the merchant's cart redrawn as
// «Візок» (win/things_window: the tabs, the search, the weight of the most, the things of the most in its title) while
// the game's cart window is open (Alt+W or the character window's button), that one held hidden. Its things as the
// server tells them (win/item_net), moved by our own packets since 3.0.24-beta.8. Its place and tab kept in
// uaro-graphics\cart-state.txt.
ThingsWindow& window();

}  // namespace uagfx::win::cartwin
