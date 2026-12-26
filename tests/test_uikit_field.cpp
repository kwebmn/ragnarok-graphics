// 3.0.27-beta.84 (F202, seen live 26.12 in «Macros»): a text longer than its field ran past the field's right edge -
// what one was typing was not seen, nor the caret; the caret stood at the end of the words while the game's, moved by
// the arrows, stood in their middle; and the words the game had chosen whole at the click (its next letter replaces
// them) were not marked. <ua-field>: the caret always seen, where the game's is, what is chosen on a ground of its own
#include <algorithm>
#include <cmath>
#include <string>

#include <RmlUi/Core/ElementText.h>

#include "rml_host.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

const char* kLong = "a sentence longer than any field of a window can hold, however wide it is made, half as long "
                    "again and then some words more";

Rml::ElementDocument* made(const std::string& words, const std::string& field = "", const std::string& caret = "",
                           const std::string& cls = "field ctl") {
    rmlhost::context(1280, 720);
    std::string error;
    Rml::ElementDocument* d = rmlhost::load(
        "<rml><head><link type=\"text/rcss\" href=\"uaui:theme.rcss\"/></head><body class=\"lw macw\"><div "
        "class=\"mrow\"><span class=\"key\">Alt+1</span><ua-field id=\"f\" class=\"" + cls + "\" " + field + ">" +
            words + "<span id=\"c\" class=\"caret\" " + caret + "></span></ua-field></div></body></rml>",
        nullptr, 0, 0, &error);
    CHECK_EQ(error, std::string());
    CHECK(d != nullptr);
    if (d) rmlhost::update();
    return d;
}
const char* kLetGo = "style=\"display: none;\"";  // its caret not shown: nobody types in it

struct Seen {
    float width = 0, words = 0, caret = 0, caretEnd = 0;  // the words' beginning and the caret from the field's left
};
Rml::ElementText* wordsOf(Rml::ElementDocument* d) {
    return rmlui_dynamic_cast<Rml::ElementText*>(d->GetElementById("f")->GetFirstChild());
}
Seen look(Rml::ElementDocument* d) {
    Rml::Element *f = d->GetElementById("f"), *c = d->GetElementById("c");
    const float x = f->GetAbsoluteOffset(Rml::BoxArea::Border).x, at = c->GetAbsoluteOffset(Rml::BoxArea::Border).x;
    Seen s;
    s.width = f->GetBox().GetSize(Rml::BoxArea::Border).x;
    if (Rml::ElementText* t = wordsOf(d)) s.words = t->GetAbsoluteOffset(Rml::BoxArea::Content).x - x;
    s.caret = at - x;
    s.caretEnd = at - x + c->GetBox().GetSize(Rml::BoxArea::Border).x;
    return s;
}
float wide(Rml::ElementDocument* d, const std::string& words) {
    return float(Rml::ElementUtilities::GetStringWidth(wordsOf(d), words));
}
void type(Rml::ElementDocument* d, const std::string& words) {
    wordsOf(d)->SetText(words);
    rmlhost::update();
}
// The field's words as the picture's font was given them, after they changed (the last ones: whole, then cut)
std::string drawn() {
    rmlhost::frame();
    std::string last;
    for (const std::string& w : rmlhost::takeWords())
        if (w != "Alt+1") last = w;
    return last;
}
bool cut(const std::string& words) {
    const auto ends = [&](const std::string& e) {
        return words.size() >= e.size() && words.compare(words.size() - e.size(), e.size(), e) == 0;
    };
    return ends("...") || ends("\xE2\x80\xA6");
}
void at(Rml::ElementDocument* d, int caret, int anchor) {  // as a window's model does: what changed alone is told
    Rml::Element* f = d->GetElementById("f");
    if (f->GetAttribute<int>("caret", -1) != caret) f->SetAttribute("caret", caret);
    if (f->GetAttribute<int>("anchor", -1) != anchor) f->SetAttribute("anchor", anchor);
    rmlhost::update();
}

}  // namespace

TEST(uikit_field_shows_the_end_of_what_is_typed) {
    Rml::ElementDocument* d = made(kLong);
    if (!d) return;
    const Seen s = look(d);
    CHECK(s.words < 0);                                           // its beginning gone to the left
    CHECK(s.caretEnd <= s.width - 4 && s.caret >= s.width - 20);  // the caret at the right, off the frame
    CHECK_EQ(drawn(), std::string(kLong));                        // its last letters there, no «...» in their place
    type(d, std::string(kLong) + " and on");                      // a few letters more: the end follows
    const Seen more = look(d);
    CHECK(more.words < s.words - 10 && std::fabs(more.caret - s.caret) < 1.5f);
    type(d, "short");  // taken back: the whole seen again
    const Seen back = look(d);
    CHECK(back.words > 4 && std::fabs(back.caret - back.words - wide(d, "short")) < 3 && back.caretEnd < back.width);
    rmlhost::close(d, true);
}

// Nobody types in it: its beginning, cut by «…», not its end
TEST(uikit_field_let_go_shows_its_beginning) {
    Rml::ElementDocument* d = made(kLong);
    if (!d) return;
    CHECK(look(d).words < 0 && !cut(drawn()));
    d->GetElementById("c")->SetProperty("display", "none");
    rmlhost::update();
    CHECK(look(d).words > 4 && cut(drawn()));
    d->GetElementById("c")->RemoveProperty("display");  // clicked again: the whole, its end
    rmlhost::update();
    CHECK(look(d).words < 0);
    CHECK_EQ(drawn(), std::string(kLong));
    rmlhost::close(d, true);
    d = made(kLong, "", kLetGo);
    if (!d) return;
    CHECK(look(d).words > 4 && cut(drawn()));
    rmlhost::close(d, true);
}

// The caret blinks by a class: nothing moves with it - not a long line, not one that stands at the right (a price)
TEST(uikit_field_nothing_moves_with_the_blink) {
    for (const char* cls : {"field ctl", "field price ctl"})
        for (const char* words : {"1500", kLong}) {
            Rml::ElementDocument* d = made(words, "", "", cls);
            if (!d) return;
            const Seen on = look(d);
            d->GetElementById("c")->SetClass("off", true);
            rmlhost::update();
            CHECK(!d->GetElementById("c")->IsVisible());
            const Seen off = look(d);
            CHECK(on.words == off.words && on.caret == off.caret);
            rmlhost::close(d, true);
        }
}

// The arrows and Home move the game's caret: ours stands there, the words where they were
TEST(uikit_field_the_caret_stands_where_the_games_does) {
    Rml::ElementDocument* d = made("hello world");
    if (!d) return;
    const Seen end = look(d);
    const float margin = d->GetElementById("c")->GetBox().GetEdge(Rml::BoxArea::Margin, Rml::BoxEdge::Left);
    CHECK(margin > 0.9f && std::fabs(end.caret - end.words - wide(d, "hello world") - margin) < 0.6f);
    at(d, 5, 5);
    const Seen middle = look(d);
    CHECK_EQ(middle.words, end.words);
    CHECK(std::fabs(end.caret - middle.caret - wide(d, " world")) < 2);
    at(d, 0, 0);
    const Seen first = look(d);
    CHECK_EQ(first.words, end.words);
    CHECK(std::fabs(first.caret - first.words) < 3);
    at(d, -1, -1);
    CHECK_EQ(look(d).caret, end.caret);
    at(d, 500, 500);  // past the end: at it
    CHECK_EQ(look(d).caret, end.caret);
    type(d, "hello");  // the letters gone, the place not told anew yet
    CHECK(std::fabs(look(d).caret - look(d).words - wide(d, "hello")) < 3);
    type(d, "");  // all taken back: at the beginning, where the first letter will stand
    CHECK(std::fabs(look(d).caret - first.caret) < 2);
    type(d, "\u043f\u0440\u0438\u0432\u0456\u0442");  // «привіт», two bytes a letter
    at(d, 4, 4);
    const Seen letter = look(d);
    CHECK(letter.caret > first.caret + 8);
    at(d, 5, 5);  // no place between a letter's bytes: before the letter
    CHECK_EQ(look(d).caret, letter.caret);
    rmlhost::close(d, true);
    d = made("1500", "style=\"text-align: right;\"");  // as a price: at the right; taken back whole, the caret alone is
    if (!d) return;
    const Seen price = look(d);
    CHECK(price.words > price.width / 2);
    type(d, "");
    CHECK(std::fabs(look(d).caret - price.caret) < 3);
    rmlhost::close(d, true);
}

// 3.0.27-beta.85 (seen live 26.12: «A long |ine» - a thin letter hidden under it): before a letter the caret's middle
// stands where that letter begins, between the two; after the last one a little off it, as it was
TEST(uikit_field_the_caret_stands_between_two_letters) {
    Rml::ElementDocument* d = made("hello world");
    if (!d) return;
    const auto middle = [&] { return (look(d).caret + look(d).caretEnd) / 2 - look(d).words; };
    CHECK(look(d).caretEnd - look(d).caret >= 1.5f);
    at(d, 4, 4);
    CHECK(std::fabs(middle() - wide(d, "hell")) < 0.6f);
    at(d, 0, 0);
    CHECK(std::fabs(middle()) < 0.6f);
    at(d, 11, 11);
    CHECK(look(d).caret - look(d).words >= wide(d, "hello world") + 0.4f);
    rmlhost::close(d, true);
}

// In a line longer than the field the caret moved back is followed, and the line stands still while it is in sight
TEST(uikit_field_a_caret_in_the_middle_of_a_long_line_is_seen) {
    Rml::ElementDocument* d = made(kLong);
    if (!d) return;
    const Seen end = look(d);
    const int size = int(std::string(kLong).size());
    at(d, size - 3, size - 3);
    CHECK_EQ(look(d).words, end.words);
    CHECK(look(d).caret < end.caret - 8);
    at(d, 20, 20);
    const Seen back = look(d);
    CHECK(back.words > end.words && back.caret >= 4 && back.caretEnd <= back.width - 4);
    at(d, 0, 0);
    const Seen first = look(d);
    CHECK(first.words > 4 && std::fabs(first.caret - first.words) < 3);
    CHECK(!cut(drawn()));  // both ends out of sight: cut by the field alone, the caret among its letters
    at(d, size, size);
    CHECK_EQ(look(d).words, end.words);
    rmlhost::close(d, true);
}

// A card laid out by numbers (win/ui_sheet: a private talk, the on-screen keyboard, the shelf's search, the site's
// sign-in) has the same field, without a frame of its own: the caret seen at the end of a long line, both in the middle
// of the box, what is chosen marked as high as the letters, not as the box
TEST(uikit_field_in_a_sheet) {
    rmlhost::context(1280, 720);
    std::string error;
    Rml::ElementDocument* d = rmlhost::load(
        "<rml><head><link type=\"text/rcss\" href=\"uaui:theme.rcss\"/></head><body class=\"sh\" style=\"width: 420px; "
        "height: 60px;\"><ua-field id=\"f\" class=\"tf\" style=\"left: 24px; top: 14px; width: 270px; height: 32px; "
        "line-height: 32px; font-size: 13px;\">" + std::string(kLong) +
            "<span id=\"c\" class=\"caret\"></span></ua-field></body></rml>",
        nullptr, 0, 0, &error);
    CHECK_EQ(error, std::string());
    CHECK(d != nullptr);
    if (!d) return;
    rmlhost::update();
    const Seen s = look(d);
    CHECK(s.words < 0 && s.caret > s.width - 20 && s.caretEnd < s.width);
    CHECK_EQ(drawn(), std::string(kLong));
    type(d, "hello");
    CHECK(std::fabs(look(d).words) < 1 && std::fabs(look(d).caret - wide(d, "hello")) < 3);
    const Rml::Box& caret = d->GetElementById("c")->GetBox();
    const float middle = d->GetElementById("c")->GetAbsoluteOffset(Rml::BoxArea::Border).y +
                         caret.GetSize(Rml::BoxArea::Border).y / 2;
    CHECK(std::fabs(middle - 30) < 2.5f && caret.GetSize(Rml::BoxArea::Border).y > 12);
    CHECK(d->GetElementById("f")->GetComputedValues().overflow_x() == Rml::Style::Overflow::Hidden);
    at(d, 5, 0);
    rmlhost::frame();
    int grounds = 0;
    for (const rmlhost::Quad& q : rmlhost::quads())
        if (std::fabs(q.x0 - 24) < 1.5f && std::fabs(q.x1 - 24 - wide(d, "hello")) < 1.5f && q.y1 - q.y0 > 13) {
            ++grounds;
            CHECK(q.y1 - q.y0 < 22 && std::fabs((q.y0 + q.y1) / 2 - 30) < 1.5f);
        }
    CHECK_EQ(grounds, 1);
    rmlhost::close(d, true);
}

// What is chosen stands on a ground of its own - the game chooses the whole line when its field is clicked
TEST(uikit_field_marks_what_is_chosen) {
    Rml::ElementDocument* d = made("hello world");
    if (!d) return;
    const auto grounds = [&] {
        rmlhost::frame();
        const float x = d->GetElementById("f")->GetAbsoluteOffset(Rml::BoxArea::Border).x;
        const float width = d->GetElementById("f")->GetBox().GetSize(Rml::BoxArea::Border).x;
        std::vector<rmlhost::Quad> out;  // inside the field, higher than a letter, wider than the caret
        for (const rmlhost::Quad& q : rmlhost::quads())
            if (q.x0 >= x + 2 && q.x1 <= x + width - 2 && q.y1 - q.y0 >= 12 && q.x1 - q.x0 > 4) out.push_back(q);
        return out;
    };
    CHECK(grounds().empty());
    for (const rmlhost::Quad& q : rmlhost::quads()) CHECK((q.rgba & 0xFF) != 0x6B);  // not even a line of it
    at(d, 11, 0);
    const Seen s = look(d);
    const float x = d->GetElementById("f")->GetAbsoluteOffset(Rml::BoxArea::Border).x + s.words;
    std::vector<rmlhost::Quad> all = grounds();
    CHECK_EQ(all.size(), size_t(1));
    if (all.size() == 1)
        CHECK(std::fabs(all[0].x0 - x) < 1.5f && std::fabs(all[0].x1 - x - wide(d, "hello world")) < 1.5f &&
              (all[0].rgba & 0xFF) > 40);
    at(d, 5, 0);  // Shift and an arrow: the caret alone moved
    all = grounds();
    CHECK(all.size() == 1 && std::fabs(all[0].x1 - x - wide(d, "hello")) < 1.5f);
    at(d, 2, 5);  // backwards, a part
    all = grounds();
    CHECK_EQ(all.size(), size_t(1));
    if (all.size() == 1)
        CHECK(std::fabs(all[0].x0 - x - wide(d, "he")) < 1.5f && std::fabs(all[0].x1 - x - wide(d, "hello")) < 1.5f);
    at(d, 3, 3);
    CHECK(grounds().empty());
    at(d, 3, 0);  // Shift+Home: the caret where it was
    CHECK_EQ(grounds().size(), size_t(1));
    at(d, 11, 0);
    d->GetElementById("c")->SetProperty("display", "none");  // let go: nothing chosen to see
    rmlhost::update();
    CHECK(grounds().empty());
    rmlhost::close(d, true);
}

// A long line chosen whole: marked as far as it is seen - from the field's left to the caret at its end, and with the
// caret at its beginning up to the field's right, never out of the field
TEST(uikit_field_marks_a_long_line_inside_its_frame) {
    Rml::ElementDocument* d = made(kLong);
    if (!d) return;
    Rml::Element* f = d->GetElementById("f");
    const int size = int(std::string(kLong).size());
    const auto ground = [&] {
        rmlhost::frame();
        rmlhost::Quad out;
        for (const rmlhost::Quad& q : rmlhost::quads())
            if ((q.rgba & 0xFF) == 0x6B && q.x1 - q.x0 > 40) out = q;  // the theme's image-color for ua-field
        out.x0 -= f->GetAbsoluteOffset(Rml::BoxArea::Border).x, out.x1 -= f->GetAbsoluteOffset(Rml::BoxArea::Border).x;
        return out;
    };
    at(d, size, 0);
    Seen s = look(d);
    rmlhost::Quad q = ground();
    CHECK(s.words < 0 && q.x0 >= 0 && q.x0 < 2.5f && std::fabs(q.x1 - s.caret) < 2.5f);
    at(d, 0, size);
    s = look(d);
    q = ground();
    CHECK(s.words > 4 && std::fabs(q.x0 - s.words) < 1.5f && q.x1 > s.width - 2.5f && q.x1 <= s.width);
    rmlhost::close(d, true);
}

// A space typed moves the caret, two spaces are two
TEST(uikit_field_spaces_are_seen) {
    Rml::ElementDocument* d = made("hello");
    if (!d) return;
    const Seen s = look(d);
    type(d, "hello ");
    CHECK(std::fabs(look(d).caret - s.caret - wide(d, " ")) < 1.5f && wide(d, " ") > 2);
    type(d, "hello  ");
    CHECK(std::fabs(look(d).caret - s.caret - 2 * wide(d, " ")) < 1.5f);
    rmlhost::close(d, true);
}
