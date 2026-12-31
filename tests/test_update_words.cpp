#include <string>

#include "core/layout.hpp"
#include "core/update_words.hpp"
#include "test.hpp"

using namespace uagfx;
using settings::Lang;

// 3.0.28-beta.36: the reasons an update tells the player, in their language
TEST(update_words_say_why_in_the_players_language) {
    const auto ru = [](const char* e) { return update::words(Lang::Ru, e); };
    CHECK_EQ(ru("no answer from raw.githubusercontent.com (error 12007)"),
             std::string("raw.githubusercontent.com не отвечает — проверьте интернет (ошибка 12007)"));
    CHECK_EQ(ru("uaro.kiev.ua answered 503 for /files/client/ab"),
             std::string("uaro.kiev.ua ответил ошибкой 503, попробуйте позже"));
    CHECK_EQ(ru("the disk has 5 MB free, 116 MB needed"),
             std::string("на диске с игрой не хватает места: свободно 5 МБ, нужно 116 МБ"));
    CHECK_EQ(ru("cannot replace C:\\uaRO\\ddraw.dll"),
             std::string("файл C:\\uaRO\\ddraw.dll занят другой программой или недоступен для записи"));
    CHECK_EQ(ru("cannot put data/a.txt in its place"),
             std::string("файл data/a.txt занят другой программой или недоступен для записи"));
    CHECK(ru("update.ini on GitHub is not signed with our key").find("без подписи uaRO Graphics") != std::string::npos);
    CHECK_EQ(ru("something new"), std::string("something new"));
    CHECK(update::words(Lang::Uk, "data/a.txt arrived damaged - try again").find("пошкодженим") != std::string::npos);
}

TEST(layout_programs_own_files_and_the_players) {
    for (const char* f : {"ddraw.dll", "uaro-render64.exe", "ready-shaders.bin", "item-texts.zip", "wings.grf",
                          "version.txt", "update.ini", "install-id.txt", "walkable.bin"})
        CHECK(layout::programs(f, false));
    for (const char* d : {"logs", "cache", "dlss", "ai", "previous", "update", "reference", "voice", "original"})
        CHECK(layout::programs(d, true));
    for (const char* f :
         {"uaro-graphics.ini", "uaro-pad.ini", "uaro-pad-binds.ini", "hud-layout.txt", "hotbar-bars.txt",
          "hotbar-own.txt", "mvp.txt", "kills.txt", "collection.txt", "stat-plans.txt", "characters.txt",
          "items-starred.txt", "camera.txt", "game-screen.txt", "client-patch.txt", "stash.txt"})
        CHECK(!layout::programs(f, false));
    for (const char* d : {"textures", "backup", "profiles", "layouts", "ui", "reports", "chat-logs"})
        CHECK(!layout::programs(d, true));
}
