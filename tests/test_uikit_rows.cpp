// 3.0.27-beta.83 (F199, seen in another player's shop on 26.12: «Total» 8 dp under its «0 z»): every window's markup
// laid out by the theme - the words of one row stand on one line, the words in a frame in its middle, nothing touches
// the frame under it. Read from the sources themselves, so a new window is looked at too: its bindings taken out, each
// {{word}} «Words», each data-for one row, each data-if shown
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <regex>
#include <sstream>

#include <RmlUi/Core/ElementText.h>

#include "rml_host.hpp"
#include "test.hpp"

namespace {

struct Markup {
    std::string name, rml;
};

// `typed`: the words one types - those right before a caret - this line instead of «Words»
std::vector<Markup> markups(const std::string& typed = "Words") {
    static const std::regex joined(R"(\)RML"\s*(?:\w+\s*)?R"RML\()"), bound(R"re(data-[a-z0-9-]+\s*=\s*"[^"]*")re"),
        field(R"re(\{\{[^}]*\}\}(\s*</span>)?(\s*<span\s+class="(?:gw)?caret"))re");
    std::vector<Markup> out;
    for (const char* folder : {"src/win", "src/uikit"})
        for (const auto& f : std::filesystem::directory_iterator(std::string(UAGFX_SOURCE_DIR) + "/" + folder)) {
            if (f.path().extension() != ".cpp") continue;
            std::ifstream in(f.path());
            std::stringstream all;
            all << in.rdbuf();
            const std::string t = std::regex_replace(all.str(), joined, "");
            for (size_t at = t.find("R\"RML("); at != std::string::npos; at = t.find("R\"RML(", at + 1)) {
                const size_t end = t.find(")RML\"", at);
                if (end == std::string::npos) break;
                std::string r = t.substr(at + 6, end - at - 6);
                if (r.find("<rml>") == std::string::npos) continue;
                // a window put together of pieces: the ones after it, up to the document's end
                for (size_t next = end; r.find("</rml>") == std::string::npos;) {
                    next = t.find("R\"RML(", next);
                    const size_t stop = next == std::string::npos ? next : t.find(")RML\"", next);
                    if (stop == std::string::npos) break;
                    r += t.substr(next + 6, stop - next - 6);
                    next = stop;
                }
                if (r.find("</rml>") == std::string::npos) r += "</body></rml>";  // closed by an ordinary string there
                r = std::regex_replace(r, field, typed + "$1$2");
                r = std::regex_replace(r, bound, "");
                for (size_t a = r.find("{{"); a != std::string::npos; a = r.find("{{", a)) {
                    const size_t b = r.find("}}", a);
                    if (b == std::string::npos) break;
                    r.replace(a, b + 2 - a, "Words");
                }
                out.push_back(Markup{f.path().stem().string(), r});
            }
        }
    return out;
}

// The one line of words in an element: its baseline (an ElementText stands on it) and its letters' size
struct Line {
    int lines = 0;
    float base = 0, size = 0;
    float middle() const { return base - 0.35f * size; }
};

bool lies(Rml::Element* e) { return e->GetComputedValues().position() != Rml::Style::Position::Absolute; }

void read(Rml::Element* e, Line& l) {
    if (!e->IsVisible(true)) return;
    for (int i = 0; i < e->GetNumChildren(); ++i) {
        Rml::Element* c = e->GetChild(i);
        auto* t = rmlui_dynamic_cast<Rml::ElementText*>(c);
        if (!t) {
            if (lies(c)) read(c, l);
        } else if (t->GetText().find_first_not_of(" \t\r\n") != Rml::String::npos) {
            const float y = t->GetAbsoluteOffset(Rml::BoxArea::Content).y;
            if (l.lines == 0) l.base = y, l.size = e->GetComputedValues().font_size();
            if (l.lines == 0 || std::fabs(y - l.base) > 3) ++l.lines;
        }
    }
}

struct Box {
    float x, y, w, h;
};

Box boxOf(Rml::Element* e) {
    const auto at = e->GetAbsoluteOffset(Rml::BoxArea::Border);
    const auto size = e->GetBox().GetSize(Rml::BoxArea::Border);
    return Box{at.x, at.y, size.x, size.y};
}

bool framed(Rml::Element* e) {  // a ground of its own or a frame round it (a line above alone is none)
    const auto& v = e->GetComputedValues();
    return v.background_color().alpha > 8 || (v.border_top_width() > 0 && v.border_bottom_width() > 0 &&
                                              v.border_top_color().alpha > 8);
}

void everyElement(const std::function<void(const std::string&, Rml::Element*)>& look,
                  const std::string& typed = "Words") {
    int windows = 0;
    const size_t before = rmlhost::log().size();
    for (const Markup& m : markups(typed)) {
        std::string error;
        rmlhost::context(1280, 720);
        Rml::ElementDocument* d = rmlhost::load(m.rml, nullptr, 0, 0, &error);
        if (!d) std::printf("  %s: %s\n", m.name.c_str(), error.c_str());
        CHECK(d != nullptr);
        if (!d) continue;
        ++windows;
        const std::function<void(Rml::Element*)> walk = [&](Rml::Element* e) {
            look(m.name, e);
            for (int i = 0; i < e->GetNumChildren(); ++i) walk(e->GetChild(i));
        };
        walk(d);
        rmlhost::close(d, true);
    }
    CHECK(windows > 50);
    CHECK(rmlhost::log().substr(before).find("rror") == std::string::npos);
}

std::string told(const std::string& window, Rml::Element* e) { return window + " ." + e->GetClassNames(); }

}  // namespace

TEST(uikit_rows_words_stand_on_one_line) {
    int rows = 0;
    std::string bad;
    everyElement([&](const std::string& window, Rml::Element* e) {
        const auto& v = e->GetComputedValues();
        if (v.display() != Rml::Style::Display::Flex || v.flex_wrap() != Rml::Style::FlexWrap::Nowrap ||
            v.flex_direction() != Rml::Style::FlexDirection::Row)
            return;
        std::vector<Line> words;
        for (int i = 0; i < e->GetNumChildren(); ++i) {
            Rml::Element* c = e->GetChild(i);
            Line l;
            // a column beside another is no row of words
            if (lies(c) && boxOf(c).h < 44 && c->GetComputedValues().overflow_y() != Rml::Style::Overflow::Auto)
                read(c, l);
            if (l.lines == 1) words.push_back(l);
        }
        if (words.size() < 2) return;
        ++rows;
        float down = 0, middles = 0;
        for (const Line& l : words) {
            down = std::max(down, std::fabs(l.base - words[0].base));
            middles = std::max(middles, std::fabs(l.middle() - words[0].middle()));
        }
        if (down > 1.4f && middles > 1.4f) bad += told(window, e) + ": " + std::to_string(down) + " apart\n";
    });
    if (!bad.empty()) std::printf("  rows not on one line:\n%s", bad.c_str());
    CHECK(bad.empty());
    CHECK(rows > 80);
}

TEST(uikit_rows_words_stand_in_the_middle_of_their_frame) {
    int frames = 0;
    std::string bad;
    everyElement([&](const std::string& window, Rml::Element* e) {
        if (!framed(e) || !e->IsVisible(true) || e == e->GetOwnerDocument()) return;
        for (int i = 0; i < e->GetNumChildren(); ++i)
            if (framed(e->GetChild(i)) && boxOf(e->GetChild(i)).h > 16) return;
        Line l;
        read(e, l);
        const Box b = boxOf(e);
        const float off = l.middle() - (b.y + b.h / 2);
        if (l.lines != 1 || b.h >= 60 || std::fabs(off) > b.h / 2) return;
        ++frames;
        if (std::fabs(off) > 2.5f) bad += told(window, e) + ": " + std::to_string(off) + "\n";
    });
    if (!bad.empty()) std::printf("  words off the middle of their frame:\n%s", bad.c_str());
    CHECK(bad.empty());
    CHECK(frames > 100);
}

// 3.0.27-beta.84 (F201, seen in the party's window 26.12: «Invite» 2 px under its field): the frames of one row - a
// field and its button, chips - stand on one line too
TEST(uikit_rows_frames_stand_on_one_line) {
    int rows = 0;
    std::string bad;
    const std::function<Rml::Element*(Rml::Element*)> firstFrame = [&](Rml::Element* e) -> Rml::Element* {
        if (!lies(e) || !e->IsVisible(true)) return nullptr;
        if (framed(e)) return e;
        for (int i = 0; i < e->GetNumChildren(); ++i)
            if (Rml::Element* f = firstFrame(e->GetChild(i))) return f;
        return nullptr;
    };
    everyElement([&](const std::string& window, Rml::Element* e) {
        const auto& v = e->GetComputedValues();
        if (v.display() != Rml::Style::Display::Flex || v.flex_wrap() != Rml::Style::FlexWrap::Nowrap ||
            v.flex_direction() != Rml::Style::FlexDirection::Row || !e->IsVisible(true))
            return;
        int frames = 0;
        float top = 0, low = 0;
        for (int i = 0; i < e->GetNumChildren(); ++i) {
            Rml::Element* f = boxOf(e->GetChild(i)).h < 44 ? firstFrame(e->GetChild(i)) : nullptr;  // no column
            if (!f || boxOf(f).h < 14 || boxOf(f).w < 4) continue;
            const float middle = boxOf(f).y + boxOf(f).h / 2;
            top = frames ? std::min(top, middle) : middle;
            low = frames ? std::max(low, middle) : middle;
            ++frames;
        }
        if (frames < 2) return;
        ++rows;
        if (low - top > 1.2f) bad += told(window, e) + ": " + std::to_string(low - top) + " apart\n";
    });
    if (!bad.empty()) std::printf("  frames of a row not on one line:\n%s", bad.c_str());
    CHECK(bad.empty());
    CHECK(rows > 30);
}

// The same day, the bag's, the cart's and the storage's cross 11 dp under their title: a window's cross stands level
// with the title, near the window's edge
TEST(uikit_rows_the_cross_stands_level_with_the_title) {
    int crosses = 0;
    std::string bad;
    everyElement([&](const std::string& window, Rml::Element* e) {
        if (!e->IsClassSet("lw")) return;
        Rml::Element *title = e->QuerySelector(".title"), *x = e->QuerySelector(".x");
        if (!title || !x) return;
        Line l;
        read(title, l);
        if (!l.lines) return;
        ++crosses;
        const Box b = boxOf(x), w = boxOf(e);
        const float off = b.y + b.h / 2 - l.middle(), edge = w.x + w.w - b.x - b.w;
        if (std::fabs(off) > 2.5f || edge < 8 || edge > 22)
            bad += told(window, e) + ": " + std::to_string(off) + " under, " + std::to_string(edge) + " off the edge\n";
    });
    if (!bad.empty()) std::printf("  crosses off their title's line:\n%s", bad.c_str());
    CHECK(bad.empty());
    CHECK(crosses > 15);
}

TEST(uikit_rows_words_do_not_touch_the_frame_under_them) {
    int gaps = 0;
    std::string bad;
    const std::function<Rml::Element*(Rml::Element*)> firstFrame = [&](Rml::Element* e) -> Rml::Element* {
        if (!lies(e)) return nullptr;
        if (framed(e)) return e;
        for (int i = 0; i < e->GetNumChildren(); ++i)
            if (Rml::Element* f = firstFrame(e->GetChild(i))) return f;
        return nullptr;
    };
    everyElement([&](const std::string& window, Rml::Element* e) {
        Rml::Element* above = nullptr;
        for (int i = 0; i < e->GetNumChildren(); ++i) {
            Rml::Element* c = e->GetChild(i);
            if (!c->IsVisible(true) || !lies(c) || boxOf(c).h < 1) continue;
            Rml::Element* frame = firstFrame(c);
            Line l;
            if (above && !framed(above) && boxOf(c).y >= boxOf(above).y + boxOf(above).h - 1) read(above, l);
            if (l.lines == 1 && frame) {
                ++gaps;
                const float gap = boxOf(frame).y - (l.base + 0.25f * l.size);  // under the letters' tails
                if (gap < 2) bad += told(window, above) + " and ." + frame->GetClassNames() + ": " +
                                    std::to_string(gap) + "\n";
            }
            above = c;
        }
    });
    if (!bad.empty()) std::printf("  words that touch the frame under them:\n%s", bad.c_str());
    CHECK(bad.empty());
    CHECK(gaps > 40);
}

// 3.0.27-beta.84 (F202): in every field of every window a line longer than it is typed - the caret is seen, and with
// it the last letters (nine windows let both run past the field's edge); a number's field - the longest it takes
TEST(uikit_rows_what_one_types_is_seen) {
    const std::string numbers[2] = {"price", "gwtxf"};
    std::string bad;
    const auto typed = [&](const std::string& only, const std::string& words) {
        int fields = 0;
        everyElement(
            [&](const std::string& window, Rml::Element* e) {
                Rml::Element* field = e->GetParentNode();
                if ((!e->IsClassSet("caret") && !e->IsClassSet("gwcaret")) || !e->IsVisible(true)) return;
                if (only.empty() ? field->IsClassSet(numbers[0]) || field->IsClassSet(numbers[1])
                                 : !field->IsClassSet(only))
                    return;
                Rml::Element* clip = field;
                while (clip != e->GetOwnerDocument() &&
                       clip->GetComputedValues().overflow_x() == Rml::Style::Overflow::Visible)
                    clip = clip->GetParentNode();
                e->SetClass("off", true);
                rmlhost::update();
                if (e->IsVisible(true)) bad += told(window, field) + ": the caret does not blink\n";
                e->SetClass("off", false);
                rmlhost::update();
                const Box c = boxOf(e), f = boxOf(clip);
                if (f.w < 1) return;  // a sheet's, as wide as its numbers say: uikit_field_in_a_sheet
                ++fields;
                if (c.x < f.x || c.x + c.w > f.x + f.w - 1)
                    bad += told(window, field) + ": the caret at " + std::to_string(int(c.x - f.x)) + " of " +
                           std::to_string(int(f.w)) + "\n";
                if (field->IsClassSet("typed") &&
                    field->GetComputedValues().text_overflow() != Rml::Style::TextOverflow::Clip)
                    bad += told(window, field) + ": «...» in the place of the letters typed\n";
            },
            words);
        return fields;
    };
    CHECK(typed("", "a line of words that no field of a window can hold, however wide it is made, half as long again "
                    "and on and on") > 12);
    CHECK_EQ(typed(numbers[0], "1,000,000,000"), 1);  // a thing's price in one's own shop
    CHECK_EQ(typed(numbers[1], "100"), 1);            // a guild position's tax
    if (!bad.empty()) std::printf("  fields that do not show what is typed:\n%s", bad.c_str());
    CHECK(bad.empty());
}
