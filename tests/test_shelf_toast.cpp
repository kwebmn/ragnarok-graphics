// 3.0.11-beta.175 (the login concept's shelf): «kweb додано на полицю · Скасувати» at the screen's top middle after
// a login put on the shelf by itself (core/shelf_toast) - its places, the mouse on «Скасувати», its words
#include <algorithm>
#include <cmath>
#include <string>

#include "core/shelf_toast.hpp"
#include "test.hpp"

using namespace uagfx;

TEST(shelf_toast_places_and_undo) {
    const std::string text = "kweb додано на полицю", undo = "Скасувати";
    const shelftoast::Layout L = shelftoast::layout(1920, 1080, 1.0f, text, undo);
    CHECK(std::abs(L.x + L.w / 2 - 960) <= 2 && L.y >= 16 && L.y + L.h < 120);
    CHECK(L.undo.x >= L.text.x + L.text.w && L.undo.x + L.undo.w <= L.w + 0.5f);
    CHECK(shelftoast::overUndo(L, L.undo.x + L.undo.w / 2, L.undo.y + L.undo.h / 2));
    CHECK(!shelftoast::overUndo(L, L.text.x + 2, L.text.y + L.text.h / 2));
    const auto w = shelftoast::words(L, text, undo, false);
    CHECK(std::any_of(w.begin(), w.end(), [&](const shelftoast::Words& x) { return x.text == text; }));
    CHECK(std::any_of(w.begin(), w.end(), [&](const shelftoast::Words& x) { return x.text == undo; }));
    CHECK(shelftoast::kShowMs == 6000);
}

// 3.0.29-beta.72: words with nothing to undo (why the game is back at its login): the pill round them alone
TEST(shelf_toast_words_alone) {
    const std::string text = "Вас отключил игровой мастер.";
    const shelftoast::Layout with = shelftoast::layout(1920, 1080, 1.5f, text, "Отменить");
    const shelftoast::Layout L = shelftoast::layout(1920, 1080, 1.5f, text, "");
    CHECK(L.w < with.w);
    CHECK(std::abs(L.x + L.w / 2 - 960) <= 2);
    CHECK(std::abs(L.text.x - (float(L.w) - L.text.x - L.text.w)) < 3.0f);  // as far from both ends
    for (float x = 0; x < float(L.w); x += 2)
        for (float y = 0; y < float(L.h); y += 2) CHECK(!shelftoast::overUndo(L, x, y));
    const auto w = shelftoast::words(L, text, "", true);
    CHECK_EQ(w.size(), size_t(1));
    CHECK(!w.empty() && w[0].text == text);
}
