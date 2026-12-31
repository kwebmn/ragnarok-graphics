// 3.0.11-beta.154 (task 4 of the remaining windows, the merchant's: the cart): «Візок» - its title with the things
// carried of the most (the server's 0x0121)
#include <string>

#include "core/cart_window.hpp"
#include "test.hpp"

using namespace uagfx;

// «Візок · 12/100» - the things in it of the most; nothing known yet (0 of 0): the name alone
TEST(cart_window_title_with_its_count) {
    CHECK(cartwindow::title("Візок", 12, 100) == "Візок \xC2\xB7 12/100");
    CHECK(cartwindow::title("Cart", 0, 100) == "Cart \xC2\xB7 0/100");
    CHECK(cartwindow::title("Візок", 0, 0) == "Візок");
}
