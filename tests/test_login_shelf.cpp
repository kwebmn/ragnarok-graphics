// 3.0.11-beta.176 (the login concept's «Полиця»): the login screen's shelf of accounts (core/login_shelf) - a card an
// account in a row under the game's logo, «Додати акаунт» after them, four in sight with ◀ ▶ beyond, the buttons under
// the row; the first launch's classic card; a card's menu
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/login_shelf.hpp"
#include "core/class_art.hpp"
#include "core/ui_sheet_model.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

loginshelf::Texts texts() {
    loginshelf::Texts t;
    t.title = "Оберіть акаунт";
    t.titleHint = "— один клік, і ви в грі";
    t.play = "Грати";
    t.enterKey = "Enter";
    t.loginWord = "логін {1}";
    t.add = "Додати акаунт";
    t.addHint = "логін і пароль один раз, далі — в один клік";
    t.other = "Інший акаунт";
    t.create = "Створити акаунт";
    t.exit = "Вийти";
    t.refused = "Пароль не підходить";
    t.busy = "Вже в грі";
    t.noChar = "Ще не грали";
    return t;
}

}  // namespace

TEST(login_shelf_places) {
    const loginshelf::Layout L = loginshelf::layout(1920, 1080, 1.0f, 3, 0);
    CHECK(L.cards.size() == 3 && L.add.w > 0);
    const float left = float(L.x) + L.cards[0].x, right = float(L.x) + L.add.x + L.add.w;
    CHECK(std::fabs((left + right) / 2 - 960) <= 2);  // the row centred
    const float gap = L.cards[1].x - (L.cards[0].x + L.cards[0].w);
    CHECK(gap > 0 && std::fabs(L.cards[2].x - (L.cards[1].x + L.cards[1].w) - gap) < 0.5f);
    CHECK(std::fabs(L.add.x - (L.cards[2].x + L.cards[2].w) - gap) < 0.5f);
    CHECK(float(L.y) + L.cards[0].y >= 300);  // under the logo
    CHECK(L.other.y > L.cards[0].y + L.cards[0].h && L.exit.x > L.create.x && L.create.x > L.other.x);
    CHECK(L.left.w == 0 && L.right.w == 0);  // nothing beyond
    using P = loginshelf::Part;
    const auto mid = [](const panel::Box& b) { return std::pair<float, float>{b.x + b.w / 2, b.y + b.h / 2}; };
    const loginshelf::Hit h = loginshelf::hitTest(L, mid(L.cards[1]).first, mid(L.cards[1]).second);
    CHECK(h.part == P::Card && h.index == 1);
    CHECK(loginshelf::hitTest(L, mid(L.add).first, mid(L.add).second).part == P::Add);
    CHECK(loginshelf::hitTest(L, mid(L.exit).first, mid(L.exit).second).part == P::Exit);
    const panel::Box dots = loginshelf::menuButton(L, 0);
    const loginshelf::Hit m = loginshelf::hitTest(L, dots.x + dots.w / 2, dots.y + dots.h / 2);
    CHECK(m.part == P::Menu && m.index == 0);
    // six accounts: four in sight, the arrows; from the third on - the fifth and sixth with «Додати акаунт»
    const loginshelf::Layout six = loginshelf::layout(1920, 1080, 1.0f, 6, 0);
    CHECK(six.cards.size() == 4 && six.add.w == 0 && six.right.w > 0 && six.left.w == 0);
    CHECK(loginshelf::hitTest(six, mid(six.right).first, mid(six.right).second).part == P::Right);
    const loginshelf::Layout later = loginshelf::layout(1920, 1080, 1.0f, 6, 3);
    CHECK(later.cards.size() == 3 && later.add.w > 0 && later.left.w > 0 && later.right.w == 0);
    CHECK(loginshelf::hitTest(later, mid(later.cards[0]).first, mid(later.cards[0]).second).index == 3);
}

// A card's menu: «Одразу в гру», «Зберігати пароль», the label, the login and password, its place, off the shelf; a
// refused password said on the card in red
TEST(login_shelf_menu_items) {
    loginshelf::Card c;
    c.name = "Raphael";
    c.job = "High Priest";
    c.level = 99;
    c.map = "prontera";
    c.login = "kweb";
    using M = loginshelf::MenuItem;
    CHECK((loginshelf::menu(c) ==
           std::vector<M>{M::AutoEnter, M::KeepPassword, M::Label, M::Edit, M::MoveLeft, M::MoveRight, M::Remove}));
    const loginshelf::Layout L = loginshelf::layout(1920, 1080, 1.0f, 1, 0);
    const auto w = loginshelf::words(L, {c}, loginshelf::Show{}, texts());
    const auto has = [&](const std::vector<loginshelf::Words>& ws, const std::string& t) {
        return std::any_of(ws.begin(), ws.end(), [&](const loginshelf::Words& x) { return x.text == t; });
    };
    CHECK(has(w, "Raphael") && has(w, "High Priest · 99 · Prontera") && has(w, "логін kweb"));
    CHECK(!has(w, "Пароль не підходить"));
    c.refused = true;
    const auto r = loginshelf::words(L, {c}, loginshelf::Show{}, texts());
    const auto red =
        std::find_if(r.begin(), r.end(), [](const loginshelf::Words& x) { return x.text == "Пароль не підходить"; });
    CHECK(red != r.end() && red->rgb == 0xFF5A4E);
    loginshelf::Card fresh;  // no character yet: its login big, «Ще не грали»
    fresh.login = "newbie";
    const auto f = loginshelf::words(L, {fresh}, loginshelf::Show{}, texts());
    CHECK(has(f, "newbie") && has(f, "Ще не грали"));
}

// The menu over its card, a row an item; the mouse on each
TEST(login_shelf_menu_places) {
    const loginshelf::Layout L = loginshelf::layout(1920, 1080, 1.0f, 2, 0);
    const loginshelf::MenuLayout M = loginshelf::menuLayout(L, 1, 7);
    CHECK(M.rows.size() == 7);
    CHECK(M.x >= L.cards[1].x - 0.5f && M.x + M.w <= L.cards[1].x + L.cards[1].w + 0.5f);
    CHECK(M.y + M.h <= L.cards[1].y + L.cards[1].h + 0.5f);
    CHECK(loginshelf::menuHit(M, M.rows[3].x + 5, M.rows[3].y + M.rows[3].h / 2) == 3);
    CHECK(loginshelf::menuHit(M, M.x - 5, M.y + 5) == -1);
}

// 3.0.11-beta.179 (the login concept: the pad on the login screen): ◀ ▶ go along the cards and stop at their ends
TEST(login_shelf_pad_moves) {
    CHECK(loginshelf::padMove(0, 3, -1) == 0);
    CHECK(loginshelf::padMove(0, 3, +1) == 1);
    CHECK(loginshelf::padMove(2, 3, +1) == 2);
    CHECK(loginshelf::padMove(1, 3, -1) == 0);
    CHECK(loginshelf::padMove(0, 0, +1) == 0);  // no cards
}

// 3.0.11-beta.181: «Персонажі» - a row a login, up to three character cards in it and «Новий персонаж» after them
TEST(login_shelf_character_rows) {
    const loginshelf::CharLayout L = loginshelf::characterRows(1920, 1080, 1.0f, {2, 1});
    CHECK(L.rows.size() == 2);
    CHECK(L.rows[0].cards.size() == 2 && L.rows[0].newChar.w > 0 && L.rows[1].cards.size() == 1);
    CHECK(L.rows[0].newChar.x > L.rows[0].cards[1].x + L.rows[0].cards[1].w - 0.5f);
    CHECK(L.rows[1].label.y > L.rows[0].label.y);
    CHECK(std::fabs(float(L.x) + float(L.w) / 2 - 960) <= 2);
    const loginshelf::CharHit h = loginshelf::characterHit(L, L.rows[1].cards[0].x + 5, L.rows[1].cards[0].y + 5);
    CHECK(h.row == 1 && h.card == 0 && !h.newChar);
    const loginshelf::CharHit n = loginshelf::characterHit(L, L.rows[0].newChar.x + 5, L.rows[0].newChar.y + 5);
    CHECK(n.row == 0 && n.newChar);
    const loginshelf::CharLayout full = loginshelf::characterRows(1920, 1080, 1.0f, {5});
    CHECK(full.rows[0].cards.size() == 3);  // three at most in a row
}

// 3.0.11-beta.181: signed in to the site - «Персонажі ›» at the title's right, «+ Новий ігровий логін» and
// «Прив'язати наявний» under the buttons; a site login with no password here says it is asked once
TEST(login_shelf_site_parts) {
    const loginshelf::Layout plain = loginshelf::layout(1920, 1080, 1.0f, 2, 0);
    const loginshelf::Layout L = loginshelf::layout(1920, 1080, 1.0f, 2, 0, true);
    CHECK(plain.chars.w == 0 && plain.newLogin.w == 0 && L.chars.w > 0 && L.newLogin.w > 0 && L.linkLogin.w > 0);
    CHECK(L.newLogin.y > L.other.y + L.other.h - 0.5f && L.linkLogin.x > L.newLogin.x);
    using P = loginshelf::Part;
    CHECK(loginshelf::hitTest(L, L.chars.x + 4, L.chars.y + L.chars.h / 2).part == P::Chars);
    CHECK(loginshelf::hitTest(L, L.newLogin.x + 4, L.newLogin.y + L.newLogin.h / 2).part == P::NewLogin);
    CHECK(loginshelf::hitTest(L, L.linkLogin.x + 4, L.linkLogin.y + L.linkLogin.h / 2).part == P::LinkLogin);
    loginshelf::Card c;
    c.login = "kweb_main";
    c.hasPassword = false;
    c.fromSite = true;
    loginshelf::Texts t;
    t.noPassword = "Пароль — ввести один раз";
    t.noChar = "Ще не грали";
    const auto w = loginshelf::words(L, {c}, loginshelf::Show{}, t);
    CHECK(std::any_of(w.begin(), w.end(),
                      [](const loginshelf::Words& x) { return x.text == "Пароль — ввести один раз"; }));
}

// 3.0.11-beta.189 (the owner: «если там много аккаунтов, сделай какието стрелочки, скрол чтобы мотать было
// интереснее. возможно еще и поиск», «чтобы мышкой скролить можно было»): the row glides to its place, the cards half
// in sight clipped to the row; a bar under it with the part in sight, a click there goes there; the arrows by the
// place it goes to
TEST(login_shelf_glides_with_a_bar) {
    using P = loginshelf::Part;
    loginshelf::Scroll sc;
    const loginshelf::Layout still = loginshelf::layout(1920, 1080, 1.0f, 10, 2, false, sc);
    CHECK(still.target == 2 && still.first == 2 && still.cards.size() == 4 && still.add.w == 0);
    CHECK(still.row.w > 0 && std::fabs(still.cards[0].x - still.row.x) < 0.5f);
    CHECK(still.bar.w > 0 && still.thumb.w > 0 && still.thumb.w < still.bar.w);
    CHECK(still.left.w > 0 && still.right.w > 0);
    sc.pos = 1.5f;  // half way from the second to the third
    const loginshelf::Layout mid = loginshelf::layout(1920, 1080, 1.0f, 10, 2, false, sc);
    CHECK(mid.target == 2 && mid.first == 1 && mid.cards.size() == 5);
    CHECK(mid.cards[0].x < mid.row.x && mid.cards[0].x + mid.cards[0].w > mid.row.x);  // half in sight at the left
    CHECK(mid.cards[4].x < mid.row.x + mid.row.w && mid.cards[4].x + mid.cards[4].w > mid.row.x + mid.row.w);
    CHECK(loginshelf::hitTest(mid, mid.row.x - 5, mid.cards[0].y + 50).part != P::Card);  // its hidden half: no card
    CHECK(mid.thumb.x > still.bar.x && mid.thumb.x < still.thumb.x);
    // the bar: a click at its end shows the last four
    const float barY = still.bar.y + still.bar.h / 2;
    CHECK(loginshelf::hitTest(still, still.bar.x + still.bar.w - 2, barY).part == P::Bar);
    CHECK(loginshelf::barFirst(still, still.bar.x + still.bar.w - 2) == loginshelf::mostFirst(10, true));
    CHECK(loginshelf::barFirst(still, still.bar.x + 1) == 0);
    CHECK(loginshelf::mostFirst(10, true) == 7 && loginshelf::mostFirst(10, false) == 6 &&
          loginshelf::mostFirst(2, true) == 0);
    // three accounts and «Додати акаунт»: all in sight, no bar, no arrows
    const loginshelf::Layout few = loginshelf::layout(1920, 1080, 1.0f, 3, 0);
    CHECK(few.bar.w == 0 && few.left.w == 0 && few.right.w == 0 && few.add.w > 0);
}

// The glide: most of the way in a few frames, there in a quarter of a second, none at once
TEST(login_shelf_glide_eases) {
    CHECK(loginshelf::glide(-1, 3, 16) == 3.0f);  // not shown yet: there
    const float a = loginshelf::glide(0, 1, 16);
    CHECK(a > 0.1f && a < 0.5f);
    float p = 0;
    for (int i = 0; i < 18; ++i) p = loginshelf::glide(p, 1, 16);  // about 0.29 s at 60 frames
    CHECK(p == 1.0f);
    CHECK(loginshelf::glide(5, 2, 16) < 5 && loginshelf::glide(5, 2, 16) > 2);
}

// The search: its field on the title row's left, its × with words in it; the cards it leaves (any case, any order of
// the words, the login, the label, the characters' names); none - its line in the row
TEST(login_shelf_search) {
    using P = loginshelf::Part;
    CHECK(loginshelf::matches("", {"kweb_main"}));
    CHECK(loginshelf::matches("KWEB", {"kweb_main", "Основний"}));
    CHECK(loginshelf::matches("осн", {"kweb_main", "Основний"}));
    CHECK(loginshelf::matches("lord kweb", {"kweb_main", "-Chaos-", "Lord Knight"}));
    CHECK(!loginshelf::matches("lord twink", {"kweb_main", "-Chaos-", "Lord Knight"}));
    loginshelf::Scroll sc;
    sc.search = true;
    sc.add = false;
    const loginshelf::Layout L = loginshelf::layout(1920, 1080, 1.0f, 0, 0, false, sc);
    CHECK(L.search.w > 0 && L.search.x < L.title.x + L.title.w / 4 && L.add.w == 0 && L.cards.empty());
    CHECK(loginshelf::hitTest(L, L.search.x + 30, L.search.y + L.search.h / 2).part == P::Search);
    CHECK(loginshelf::hitTest(L, L.searchClear.x + L.searchClear.w / 2, L.searchClear.y + 5).part == P::SearchClear);
    loginshelf::Texts t;
    t.searchHint = "Пошук…";
    t.noMatch = "Нічого не знайдено";
    loginshelf::Show sh;
    const auto has = [](const std::vector<loginshelf::Words>& w, const std::string& text) {
        return std::any_of(w.begin(), w.end(), [&](const loginshelf::Words& x) { return x.text == text; });
    };
    CHECK(has(loginshelf::words(L, {}, sh, t), "Пошук…"));
    CHECK(!has(loginshelf::words(L, {}, sh, t), "Нічого не знайдено"));  // nothing typed: no line
    sh.search = "zz";
    CHECK(has(loginshelf::words(L, {}, sh, t), "zz") && has(loginshelf::words(L, {}, sh, t), "Нічого не знайдено"));
    for (const loginshelf::Words& x : loginshelf::words(L, {}, sh, t))
        CHECK_EQ(x.typed, x.text == "zz");  // 3.0.27-beta.84: a field one types into, its caret the window's
    const loginshelf::Layout plain = loginshelf::layout(1920, 1080, 1.0f, 3, 0);
    CHECK(plain.search.w == 0);
    // a card's words are the row's (clipped to it), the buttons' not
    std::vector<loginshelf::Card> cards(1);
    cards[0].login = "kweb_main";
    const loginshelf::Layout one = loginshelf::layout(1920, 1080, 1.0f, 1, 0);
    loginshelf::Texts t2;
    t2.other = "Інший акаунт";
    const auto w = loginshelf::words(one, cards, loginshelf::Show{}, t2);
    for (const loginshelf::Words& x : w) {
        if (x.text == "kweb_main") CHECK(x.row);
        if (x.text == "Інший акаунт") CHECK(!x.row);
        CHECK(!x.typed);
    }
    // a card's label typed: that field, not the search (its words stay)
    loginshelf::Show label;
    label.editing = 0;
    label.editText = "Основний";
    label.search = "zz";
    for (const loginshelf::Layout& l : {one, L})
        for (const loginshelf::Words& x : loginshelf::words(l, cards, label, t))
            CHECK_EQ(x.typed, x.text == "Основний");
}

// 3.0.11-beta.181: a site login's menu has «Змінити пароль гри»; one only on the site (not on this computer's shelf)
// - its password typed once and the game password changed, nothing of this computer's
TEST(login_shelf_site_menu) {
    using M = loginshelf::MenuItem;
    loginshelf::Card c;
    c.fromSite = true;
    const std::vector<M> both = loginshelf::menu(c);
    CHECK(both.size() == 8 && both.back() == M::GamePassword);
    c.localRow = false;
    CHECK((loginshelf::menu(c) == std::vector<M>{M::Edit, M::GamePassword}));
}

// 3.0.18-beta.41 (docs/superpowers/plans/2026-11-09-uaui-migration.md, stage 5): uaUI's «Полиця» - what paint()
// draws as the markup's data: the cards cut at the row, the buttons' plates outside it, a portrait for an art
TEST(login_shelf_sheet_holds_what_it_paints) {
    const loginshelf::Layout L = loginshelf::layout(1920, 1080, 1.0f, 2, 0, true);
    panel::Picture art;
    art.width = art.height = 64;
    art.px.assign(64 * 64, 0xFF336699u);
    loginshelf::Card a, b;
    a.art = &art;
    sheet::Model m;
    loginshelf::sheetOf(m, L, {a, b}, loginshelf::Show{}, texts());
    CHECK(m.clip.w > 0 && m.clipped.boxes.size() >= 2 && m.clipped.arts.size() == 1);
    CHECK(m.clipped.arts[0].art == &art && m.clipped.arts[0].corners == uint8_t(classart::kTopCorners));
    bool other = false;  // «Інший акаунт»'s plate, not cut
    for (const sheet::Box& x : m.under.boxes)
        other = other || (x.box.x == L.other.x && x.box.y == L.other.y && x.fillA >= 0.7f);
    CHECK(other);
}

// 3.0.22-beta.34 (the owner 20.11, the game in a window: «чтото наверное у нас не так с настройками екрана если играть
// не на полный екран а в окне» - the cards cut at the right, the buttons over the news, the views and the status): the
// shelf as big as the window lets it - the width less its sides, the height above the login's strip; as it was where
// it fits (4K full screen)
TEST(login_shelf_fits_a_window) {
    const float below = 110 * 2.0f;  // the strip with its news at the scale 2
    CHECK_EQ(loginshelf::fitScale(3840, 2160, below, 2.0f, true), 2.0f);
    const float s = loginshelf::fitScale(2040, 1146, below, 2.0f, true);  // the owner's window, 175 % and the text
    CHECK(s < 2.0f && s > 1.5f);
    const loginshelf::Layout L = loginshelf::layout(2040, 1146, s, 6, 0, true, loginshelf::Scroll{}, below);
    CHECK(L.x >= 0 && L.x + L.w <= 2040);           // no card cut at the right
    CHECK(L.y >= 0 && L.y + L.h <= 1146 - int(below));  // the buttons and the links above the strip
    const loginshelf::Layout old = loginshelf::layout(3840, 2160, 2.0f, 6, 0, true);
    CHECK(old.y == 2160 / 2 - old.h / 2);  // full screen: where it always stood
    CHECK(loginshelf::fitScale(640, 360, below, 2.0f, true) >= 0.5f);  // never below the reading scale's least
}

// 3.0.22-beta.39 (the owner 20.11 over the MCP: «Персонажі» in his 2040 x 1147 window - the fourth row under the news
// and the login's strip, «Lord Knight · 99» cut to «Lord Knight · 9»): the rows in sight as many as fit above the
// strip (the rest by the arrows), the width fitted, a character's words whole or cut with «…»
TEST(login_shelf_character_rows_fit_a_window) {
    const float below = 110 * 2.0f;
    const loginshelf::CharLayout L = loginshelf::characterRows(2040, 1147, 2.0f, {1, 1, 1, 3, 2}, 0, below);
    CHECK(!L.rows.empty() && L.rows.size() < 5);
    const loginshelf::CharRow& last = L.rows.back();
    CHECK(float(L.y) + last.newChar.y + last.newChar.h <= 1147 - below + 0.5f);  // above the strip and its news
    CHECK(L.down.w > 0);                                                       // the rest below, by the arrow
    CHECK(float(L.y) + L.down.y + L.down.h <= 1147 - below + 0.5f);
    const loginshelf::CharLayout narrow = loginshelf::characterRows(1300, 800, 2.0f, {3}, 0, 0);
    CHECK(narrow.x >= 0 && narrow.x + narrow.w <= 1300);
    loginshelf::CharLogin g;
    g.login = "mnsword1";
    g.hasPassword = true;
    siteapi::SiteChar ch;
    ch.name = "-Chaos-";
    ch.job = "Lord Knight";
    ch.level = 99;
    ch.map = "morocc";
    g.chars = {ch, ch};
    g.chars[1].job = "Lord Knight of the very long name";
    loginshelf::CharTexts t;
    t.title = "Персонажі";
    t.back = "‹ Акаунти";
    t.newChar = "+ Новий персонаж";
    const loginshelf::CharLayout one = loginshelf::characterRows(2040, 1147, 2.0f, {2}, 0, below);
    bool whole = false, cut = false;
    for (const loginshelf::Words& w : loginshelf::characterWords(one, {g}, loginshelf::CharShow{}, t)) {
        CHECK(panel::wordsWidth(w.text, w.px, w.bold) <= w.box.w + 0.5f);  // nothing past its box
        whole = whole || w.text == "Lord Knight · 99";
        cut = cut || (w.text.size() > 3 && w.text.compare(w.text.size() - 3, 3, "…") == 0);
    }
    CHECK(whole && cut);
}

// 3.0.24-beta.56 (the owner's «давай», item 7: the pad on «Полиця»'s «Персонажі» - B alone before): the pad's frame
// over the characters - ↑ ↓ a login's row, ← → its characters and, last, its «Новий персонаж»; kept inside
TEST(login_shelf_pad_walks_the_characters) {
    using loginshelf::CharFocus;
    const std::vector<int> counts{2, 0, 3};  // the logins' characters
    CharFocus f;
    f = loginshelf::charPadMove(f, counts, 0, 1);
    CHECK(f.row == 0 && f.card == 1);
    f = loginshelf::charPadMove(f, counts, 0, 1);
    CHECK(f.row == 0 && f.card == 2);  // the row's «Новий персонаж»
    f = loginshelf::charPadMove(f, counts, 0, 1);
    CHECK(f.row == 0 && f.card == 2);  // the end: kept
    f = loginshelf::charPadMove(f, counts, 1, 0);
    CHECK(f.row == 1 && f.card == 0);  // no characters: its «Новий персонаж» alone
    f = loginshelf::charPadMove(f, counts, 1, 0);
    CHECK(f.row == 2 && f.card == 0);
    f = loginshelf::charPadMove(f, counts, 5, 0);
    CHECK(f.row == 2);
    f = loginshelf::charPadMove(f, counts, -9, -9);
    CHECK(f.row == 0 && f.card == 0);
    CHECK(loginshelf::charPadMove(CharFocus{}, {}, 1, 1).row == 0);  // none: as it is
    CHECK_EQ(loginshelf::firstToSee(5, 0, 4), 2);  // row 5 with 4 in sight from 0: from 2
    CHECK_EQ(loginshelf::firstToSee(1, 3, 4), 1);  // above: up to it
    CHECK_EQ(loginshelf::firstToSee(2, 1, 4), 1);  // in sight: kept
}
