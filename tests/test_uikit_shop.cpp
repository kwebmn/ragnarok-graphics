// The NPC's shop as RmlUi lays it out (uikit/shop_live): each ware, row of the cart and button is found where it is
// drawn, the lists go on under their bars, the words have room in each language
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include <RmlUi/Core/ElementUtilities.h>

#include "core/settings/strings.hpp"
#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/in_sight.hpp"
#include "uikit/shop_live.hpp"
#include "uikit/ui_check.hpp"

using namespace uagfx;
namespace sw = uagfx::shopwin;
namespace sl = uagfx::uikit::shop;
namespace uicheck = uagfx::uikit::uicheck;
using settings::Lang;
using settings::Text;
using sw::Hit;
using sw::Part;

namespace {

constexpr Lang kLangs[] = {Lang::Uk, Lang::Ru, Lang::En};

sw::Texts texts(Lang in = Lang::Uk) {
    const auto say = [in](Text text) { return std::string(settings::tr(in, text)); };
    sw::Texts t;
    t.title = say(Text::ShopTitle), t.buy = say(Text::ShopBuy), t.sell = say(Text::ShopSell);
    t.search = say(Text::ShopSearch), t.ware = say(Text::ShopWare), t.price = say(Text::ShopPrice);
    t.weight = say(Text::ShopWeight), t.cart = say(Text::ShopCart), t.amount = say(Text::ShopAmount);
    t.sum = say(Text::ShopSum), t.total = say(Text::ShopTotal), t.left = say(Text::ShopLeft);
    t.after = say(Text::ShopAfter), t.weightBuy = say(Text::ShopWeightBuy), t.weightSell = say(Text::ShopWeightSell);
    t.clear = say(Text::ShopClear), t.etc = say(Text::ShopSellEtc), t.note = say(Text::ShopNote);
    t.empty = say(Text::ShopEmpty), t.waiting = say(Text::ShopWaiting), t.notFound = say(Text::SearchNothing);
    t.nothingToSell = say(Text::ShopNothingToSell);
    t.choose = say(Text::ShopChoose), t.toCart = say(Text::ShopToCart), t.plus = "+1", t.minus = "\xE2\x88\x92" "1";
    t.typeAmount = say(Text::ShopKeyAmount), t.remove = say(Text::ShopRemove), t.info = say(Text::ShopInfo);
    t.close = say(Text::SkillsPadClose), t.space = say(Text::ShopSpace), t.click = say(Text::KeyClick);
    t.all = say(Text::KeyHintPickAll), t.editHint = say(Text::ShopEditHint);
    return t;
}

sw::Data stock(int n) {
    sw::Data d;
    d.name = "Tool Dealer", d.place = "prontera", d.zeny = 100000, d.weightMost = 2630;
    for (int i = 0; i < n; ++i)
        d.wares.push_back({501 + i, 50 + i, 10, 0, 0, true, "Ware " + std::to_string(i), nullptr});
    return d;
}

sw::Data bag(int n) {  // to sell, four of each
    sw::Data d = stock(n);
    d.tab = sw::Tab::Sell;
    for (sw::Ware& w : d.wares) w.count = 4;
    return d;
}

// The window told what it shows, laid out, its boxes taken - as each frame of it in the game
struct Window {
    sw::Data d;
    sw::Show sh;
    sw::Texts t = texts();
    sl::Model m;
    Rml::ElementDocument* doc = nullptr;
    sw::Layout L;

    explicit Window(sw::Data shop, float scale = 1) : d(std::move(shop)), scale(scale) {}
    Window(const Window&) = delete;
    ~Window() { rmlhost::close(doc); }
    void lay() {
        const uikit::Sources from = {[](const panel::Picture*) { return std::string("icon"); },
                                     [](int, float h, float& w) {
                                         w = h;
                                         return std::string("badge");
                                     }};
        sl::fill(m, d, sh, t, scale, from);
        if (!doc) {
            std::string error;
            doc = rmlhost::load(sl::rml(), [this](Rml::DataModelConstructor& c) { sl::bind(c, m); }, 100, 80, &error);
            CHECK_EQ(error, std::string());
        }
        rmlhost::update();
        CHECK(sl::refit(doc, L));
    }
    std::vector<panel::Box> boxes(const char* selector) const {  // of what is shown
        std::vector<panel::Box> out;
        const Rml::Vector2f from = doc->GetAbsoluteOffset(Rml::BoxArea::Border);
        for (Rml::Element* e : uikit::shownOf(*doc, selector)) {
            const Rml::Vector2f at = e->GetAbsoluteOffset(Rml::BoxArea::Border) - from;
            const Rml::Vector2f size = e->GetBox().GetSize(Rml::BoxArea::Border);
            out.push_back({at.x, at.y, size.x, size.y});
        }
        return out;
    }
    std::string words(const char* selector) const {
        const auto found = uikit::shownOf(*doc, selector);
        return found.empty() ? std::string() : found[0]->GetInnerRML();
    }
    panel::Box box(Part part, int index = -1) const { return panel::spotOf(L, Hit{part, index}); }
    Hit at(const panel::Box& b) const { return panel::hitAt(L, b.x + b.w / 2, b.y + b.h / 2, sw::kGround); }

private:
    float scale;
};

float right(const panel::Box& b) { return b.x + b.w; }
float bottom(const panel::Box& b) { return b.y + b.h; }
bool near(float a, float b, float within = 1) { return std::abs(a - b) <= within; }

}  // namespace

// 3.0.18-beta.99: the tabs, the search, the list's rows (scrolled), the cart's − amount + × and its row, the confirm
// and the clear; 3.0.29-beta.57: each row by its ware
TEST(uikit_shop_each_part_is_found_where_it_is_drawn) {
    Window w(stock(14));
    w.d.cart = {{3, 5}, {4, 1}};
    w.sh.scroll = 2;
    w.lay();
    CHECK(near(float(w.L.w), 1000, 2.5f));
    CHECK_EQ(w.boxes(".wr").size(), size_t(10));
    CHECK(w.box(Part::Ware, 1).w == 0 && w.box(Part::Ware, 12).w == 0);  // the two scrolled past, the ones below
    CHECK(near(w.box(Part::Ware, 3).y - w.box(Part::Ware, 2).y, sw::rowStep(1), 0.5f));
    for (const Hit hit : {Hit{Part::Ware, 5}, Hit{Part::Tab, 0}, Hit{Part::Tab, 1}, Hit{Part::Search},
                          Hit{Part::Less, 4}, Hit{Part::Amount, 4}, Hit{Part::More, 3}, Hit{Part::TakeBack, 3},
                          Hit{Part::Confirm}, Hit{Part::Clear}, Hit{Part::Close}, Hit{Part::ListBar},
                          Hit{Part::Title}})
        CHECK(w.at(panel::spotOf(w.L, hit)) == hit);
    const panel::Box line = w.box(Part::Line, 3), less = w.box(Part::Less, 3);
    CHECK((panel::hitAt(w.L, line.x + 60, line.y + 10, sw::kGround) == Hit{Part::Line, 3}));
    CHECK(near(right(line) - less.x, 240, 4));
    CHECK(w.box(Part::Etc).w == 0 && w.box(Part::CartBar).w == 0);
    CHECK(w.box(Part::Cart).x > right(w.box(Part::List)));
    const panel::Box cart = w.box(Part::Cart);
    CHECK((panel::hitAt(w.L, cart.x + 50, bottom(cart) - 5, sw::kGround) == Hit{Part::Cart, -1}));  // under its rows
    CHECK((panel::hitAt(w.L, 5, bottom(cart), sw::kGround) == Hit{Part::Body, -1}));
}

// Its zoom: the same places, larger
TEST(uikit_shop_of_another_size) {
    Window one(stock(14)), two(stock(14), 1.5f);
    for (Window* w : {&one, &two}) w->d.cart = {{3, 5}}, w->lay();
    CHECK(near(float(two.L.w), 1.5f * float(one.L.w), 3) && near(float(two.L.h), 1.5f * float(one.L.h), 6));
    CHECK(near(two.box(Part::More, 3).x, 1.5f * one.box(Part::More, 3).x, 3));
}

// 3.0.29-beta.58: the corner takes rows from both sides, or adds them to both: the window is as much lower or higher -
// of a shorter list alone it kept its height (ten rows to four: 11 px lower of 210, an empty band under the list)
TEST(uikit_shop_both_sides_grow_and_shrink_with_the_corner) {
    Window w(stock(30));
    for (int i = 0; i < 20; ++i) w.d.cart.push_back({i, 1});
    w.lay();
    const int ten = w.L.h;
    CHECK(w.boxes(".wr").size() == 10 && w.boxes(".line").size() == 6);
    for (const int rows : {6, 8, 12, 16}) {
        w.sh.rows = rows;
        w.lay();
        CHECK(near(float(w.L.h - ten), float(rows - 10) * sw::rowStep(1), 1.5f));
        CHECK(w.boxes(".wr").size() == size_t(rows) && w.boxes(".line").size() == size_t(rows - 4));
        CHECK(near(bottom(w.box(Part::Cart)), bottom(w.boxes(".line").back()), 1.5f));
    }
    w.sh.rows = 16, w.sh.cartScroll = 99;  // the cart's last row at its foot, however many rows it shows
    sw::follow(w.d, w.sh);
    CHECK_EQ(w.sh.cartScroll, 20 - 12);
}

// The frame, the mark of what is in the cart: neither moves its row's icon nor its name (each did, by 2 px)
TEST(uikit_shop_marks_do_not_move_a_row) {
    Window w(stock(8));
    w.d.cart = {{1, 5}, {2, 1}};
    w.sh.framed = true, w.sh.ware = 2;
    w.lay();
    const std::vector<panel::Box> names = w.boxes(".wn"), icons = w.boxes(".wr .ic"), rows = w.boxes(".wr");
    CHECK(names.size() == 8 && icons.size() == 8 && rows.size() == 8);
    for (size_t i = 1; i < names.size(); ++i) {
        CHECK(near(names[i].x, names[0].x, 0.1f) && near(icons[i].x, icons[0].x, 0.1f));
        CHECK(near(names[i].y - rows[i].y, names[0].y - rows[0].y, 1.01f));  // to the screen's whole pixels
    }
    const std::vector<panel::Box> frame = w.boxes(".wr .fr"), marks = w.boxes(".wr .inc");
    CHECK(frame.size() == 1 && marks.size() == 2);
    if (frame.size() != 1 || marks.size() != 2 || rows.size() != 8) return;
    CHECK(near(frame[0].y, rows[2].y) && near(frame[0].h, rows[2].h) && near(frame[0].w, rows[2].w));
    CHECK(near(marks[0].y, rows[1].y) && near(marks[0].h, rows[1].h));
    w.sh.cartFocus = true, w.sh.line = 1;
    w.lay();
    CHECK(w.boxes(".wr .fr").empty() && w.boxes(".line .fr").size() == 1);
    CHECK(near(w.boxes(".line .fr")[0].y, w.box(Part::Line, 2).y));
}

// A list with nothing in it says why: it was left empty
TEST(uikit_shop_an_empty_list_says_why) {
    Window w(stock(5));
    w.lay();
    CHECK(w.boxes(".wlist .none").empty() && w.words(".cart .none") == w.t.empty);
    w.sh.search.text = "zzz";
    w.lay();
    CHECK_EQ(w.words(".wlist .none"), std::string("За «zzz» нічого не знайдено."));
    CHECK(w.boxes(".wr").empty() && w.box(Part::Ware, 0).w == 0);
    w.d = bag(0), w.sh.search = {};
    w.lay();
    CHECK_EQ(w.words(".wlist .none"), w.t.nothingToSell);
    w.d.waiting = true;
    w.lay();
    CHECK_EQ(w.words(".wlist .none"), w.t.waiting);
    w.d = bag(3), w.d.cart = {{0, 1}};
    w.lay();
    CHECK(w.boxes(".none").empty());
}

// The search: its hint, words with the caret at their end - in sight however long they are; all of them chosen
TEST(uikit_shop_search_is_typed_into) {
    Window w(stock(5));
    w.lay();
    CHECK(w.words(".qh") == w.t.search && w.boxes(".q .caret").empty());
    w.sh.typing = w.sh.caretOn = true;
    w.lay();
    CHECK(w.boxes(".qh").empty() && w.boxes(".q .caret").size() == 1);
    w.sh.search = {"a very very long name nobody has ever given to any of the things a shop could have", false};
    w.lay();
    const panel::Box field = w.box(Part::Search), caret = w.boxes(".q .caret")[0];
    CHECK(caret.x > field.x + field.w / 2 && right(caret) <= right(field) && caret.h > 14);
    CHECK(caret.y >= field.y && bottom(caret) <= bottom(field));
    CHECK_EQ(w.m.chosen, -1);
    w.sh.search.all = true;
    w.lay();
    CHECK_EQ(w.m.chosen, 0);
    w.sh.typing = false;
    w.lay();
    CHECK(w.m.chosen == -1 && w.boxes(".q .caret").empty());
}

// More wares than rows: a bar beside them, between the columns, its thumb where the list is; the cart's likewise
TEST(uikit_shop_bars_beside_the_lists) {
    Window w(bag(30));
    w.lay();
    const panel::Box list = w.box(Part::List), bar = w.box(Part::ListBar), track = w.boxes(".wlist .tr")[0];
    CHECK(bar.x >= right(list) - 1 && right(bar) < w.box(Part::Cart).x && near(bar.h, list.h));
    CHECK(near(track.h, list.h) && track.x > right(list) && right(track) <= right(bar));
    panel::Box thumb = w.boxes(".wlist .th")[0];
    CHECK(near(thumb.y, list.y) && near(thumb.h, list.h / 3, 1.5f) && near(thumb.w, 5));
    CHECK(w.boxes(".cart .bar").empty());
    for (int i = 0; i < 12; ++i) sw::put(w.d, i, 1);
    w.sh.scroll = 20, w.sh.cartScroll = 6;
    w.lay();
    thumb = w.boxes(".wlist .th")[0];
    CHECK(near(bottom(thumb), bottom(list), 1.5f));
    const panel::Box cart = w.box(Part::Cart), second = w.box(Part::CartBar), half = w.boxes(".cart .th")[0];
    CHECK(second.x >= right(cart) - 1 && right(second) <= float(w.L.w) && near(half.h, cart.h / 2, 1.5f));
    CHECK(near(bottom(half), bottom(cart), 1.5f));
    CHECK_EQ(w.boxes(".line").size(), size_t(6));
    w.sh.rows = 16, w.d = bag(16), w.sh.scroll = 0;
    w.lay();
    CHECK(w.boxes(".bar").empty() && w.boxes(".wr").size() == 16);  // all of it seen
}

// 3.0.24-beta.52 (the audit 28.11, item 10): the corner's rows - thirteen of 35, what stands below under the last
TEST(uikit_shop_rows_of_its_corner) {
    Window w(stock(20));
    w.lay();
    const int before = w.L.h;
    w.sh.rows = 13;
    w.lay();
    CHECK(w.box(Part::Ware, 12).w > 0 && w.box(Part::Ware, 13).w == 0);
    CHECK(near(w.box(Part::Ware, 12).y - w.box(Part::Ware, 0).y, 12 * sw::rowStep(1)));
    CHECK(near(w.box(Part::List).h, 13 * sw::rowStep(1)));
    CHECK(near(float(w.L.h - before), 3 * sw::rowStep(1), 1.5f));
    CHECK(w.boxes(".foot")[0].y >= bottom(w.box(Part::Ware, 12)) - 0.5f);
}

// A long name ends in dots before its number and its price: they stood over it
TEST(uikit_shop_a_long_name_leaves_the_rest_of_its_row) {
    Window w(bag(3));
    const std::string name = "Very Very Strong Headgear of the Ancient Hero [4] of Prontera's Royal Guard";
    w.d.wares[1].name = name, w.d.wares[1].count = 120, w.d.wares[1].refine = 7;
    w.d.cart = {{1, 100}};
    w.lay();
    const panel::Box words = w.boxes(".wn")[1], count = w.boxes(".cnt")[1], mark = w.boxes(".mk")[0];
    const panel::Box price = w.boxes(".pr")[1];
    CHECK(words.w > 150 && right(words) <= count.x + 0.5f && right(count) <= mark.x && right(mark) <= price.x + 0.5f);
    CHECK_EQ(w.words(".wr .cnt"), std::string("\xC3\x97" "4"));
    CHECK_EQ(w.m.wares[1].name, "+7 " + name);
    CHECK(right(w.boxes(".ln")[0]) <= w.box(Part::Less, 1).x + 0.5f);
    CHECK(near(w.box(Part::Less, 1).w, 22) && near(w.box(Part::TakeBack, 1).w, 22));  // its small parts keep their size
    CHECK(near(words.h, w.boxes(".wn")[0].h, 0.5f));  // on one line
    for (const char* whole : {".cnt", ".mk", ".pr"})
        for (Rml::Element* e : uikit::shownOf(*w.doc, whole)) {
            const float needs = float(Rml::ElementUtilities::GetStringWidth(e, e->GetInnerRML()));
            CHECK(e->GetBox().GetSize(Rml::BoxArea::Content).x >= needs - 1);
        }
    for (const panel::Box& each : w.boxes(".pr")) CHECK(near(right(each), right(w.boxes(".hp2")[0])));  // a column
    for (const panel::Box& each : w.boxes(".wt")) CHECK(near(right(each), right(w.boxes(".hwt")[0])));
    const panel::Box amount = w.boxes(".am")[0], head = w.boxes(".ha")[0];
    CHECK(near(right(w.boxes(".sm")[0]), right(w.boxes(".hs")[0])));
    CHECK(near(amount.x + amount.w / 2, head.x + head.w / 2));
}

// What it says under the cart: where the numbers are from; asked first or refused - in gold for a while; an amount
// typed - what the keys do and its most
TEST(uikit_shop_note_says_what_matters_now) {
    Window w(bag(2));
    w.lay();
    CHECK(w.words(".note") == w.t.note && w.boxes(".note.told").empty());
    w.sh.said = "«Ware 0» має карту";
    w.lay();
    CHECK(w.words(".note") == w.sh.said && w.boxes(".note.told").size() == 1);
    sw::typeDigit(w.d, w.sh.edit, 1, '3');
    w.lay();
    CHECK(w.words(".note") == settings::fmt(w.t.editHint, {"4"}) && w.boxes(".note.told").size() == 1);
    CHECK(w.words(".am.typed span") == "3" && w.box(Part::Line, 1).w > 0);
}

// Money short, too heavy: said in red, the confirm is not lit
TEST(uikit_shop_totals_warn) {
    Window w(stock(3));
    w.d.cart = {{0, 2}};
    w.lay();
    CHECK(w.boxes(".go.ok").size() == 1 && w.boxes(".tv.red").empty() && w.boxes(".clr.on").size() == 1);
    CHECK_EQ(w.words(".tv"), std::string("100 z"));
    w.d.zeny = 99;
    w.lay();
    CHECK(w.boxes(".go.ok").empty() && w.boxes(".tv.red").size() == 1);
    w.d.zeny = 100000, w.d.weight = 1400;
    w.lay();
    CHECK(w.boxes(".tv.amber").size() == 1 && w.boxes(".tv.red").empty());
    w.d.weight = 2629;
    w.lay();
    CHECK(w.boxes(".tv.red").size() == 1);
    w.d.cart.clear();
    w.lay();
    CHECK(w.boxes(".clr.on").empty() && w.boxes(".go.ok").empty());
}

// 3.0.24-beta.21 (the spec's «Крамниця NPC: продати»: «вся вкладка «Різне» кнопкой»): the sale's own button beside
// «Очистити»; none while buying
TEST(uikit_shop_the_sale_has_the_misc_button) {
    Window w(bag(3));
    w.lay();
    CHECK(w.box(Part::Etc).w > 0 && (w.at(w.box(Part::Etc)) == Hit{Part::Etc, -1}));
    w.d.tab = sw::Tab::Buy;
    w.lay();
    CHECK(w.box(Part::Etc).w == 0);
}

// 3.0.22-beta.7: the footer's keys with «Shift+click» among them - eight - and every other word of the window, in the
// interface's own letters, in each language; the controller's five
TEST(uikit_shop_words_fit_in_each_language) {
    rmlhost::plex(true);
    for (const Lang lang : kLangs)
        for (const bool sale : {false, true})
            for (const bool pad : {false, true}) {
                Window w(sale ? bag(12) : stock(12));
                w.t = texts(lang);
                w.d.weight = 1103;
                for (int i = 0; i < 3; ++i) sw::put(w.d, i, 3);
                w.sh.pad = pad;
                w.lay();
                const std::vector<panel::Box> keys = w.boxes(".foot .key");
                CHECK_EQ(keys.size(), size_t(pad ? 5 : 8));
                for (const panel::Box& k : keys) CHECK(k.x >= 15 && right(k) <= float(w.L.w) - 15);
                for (const uicheck::Word& word : uicheck::words(w.doc, {0.4f, 0.4f, 0.4f})) CHECK(!word.cut);
                CHECK(w.boxes(".tg").size() == (pad ? 2u : 0u) && w.boxes(".go .cap").size() == (pad ? 0u : 1u));
                CHECK(w.box(Part::Etc).w == 0 || near(w.box(Part::Etc).y, w.box(Part::Clear).y));  // on one line
            }
    rmlhost::plex(false);
}
