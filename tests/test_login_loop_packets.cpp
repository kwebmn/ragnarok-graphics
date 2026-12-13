#include <fstream>
#include <sstream>
#include <string>

#include "test.hpp"

namespace {

std::string sourceOf(const std::string& path) {
    std::ifstream f(std::string(UAGFX_SOURCE_DIR) + "/" + path, std::ios::binary);
    std::stringstream text;
    text << f.rdbuf();
    return text.str();
}

// A function's text from its head to its closing brace (the first line that is a lone «}»)
std::string bodyOf(const std::string& text, const std::string& head) {
    const size_t a = text.find(head);
    if (a == std::string::npos) return "";
    const size_t b = text.find("\n}\n", a);
    return text.substr(a, b == std::string::npos ? std::string::npos : b - a);
}

}  // namespace

// 3.0.26-beta.1 (R-B4Q3S8: a super novice's «Візок» with the alchemist's things after the character select): the map
// server's welcome 0x0073 is taken by uaRO.exe's login mode's loop (FUN_005a1e00: its case 0x73 starts the game) and
// never by the game's (the call at 0x579B02) - each watcher of the game's loop that starts anew with it is told of it
// by the login's loop too
TEST(map_welcome_from_the_login_loop_reaches_the_watchers_that_start_anew_with_it) {
    const std::string login = bodyOf(sourceOf("src/win/packet_tap.cpp"), "takeLogin(void* connection");
    CHECK(!login.empty());
    CHECK(login.find("0x0073") != std::string::npos);
    const struct {
        const char* file;
        const char* call;  // as the game's loop's take() calls it
    } watchers[] = {
        {"src/win/item_net.cpp", "itemnet::packet("},        // the things known: the bag, the cart, the storage
        {"src/win/ground_items.cpp", "groundwin::packet("},  // the items on the ground
        {"src/win/upkeep_watch.cpp", "upkeepwatch::packet("},  // the pet's trace
    };
    for (const auto& w : watchers) {
        CHECK(sourceOf(w.file).find("0x0073") != std::string::npos);
        CHECK(login.find(w.call) != std::string::npos);
    }
}
