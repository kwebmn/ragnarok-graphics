// 3.0.27-beta.85 (F204, seen live 26.12: ten whispers written, the first two nowhere to be read): the talk of a
// whisper's window and of a chat room (uikit/talk_log) - <ua-log> stands at its end and goes on with it, read back it
// keeps its place while new lines come, a pill tells how many and leads back; one's own words bring the end back
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/talk_log.hpp"

using namespace uagfx;

namespace {

constexpr uint32_t kCard = 0x10141C, kText = 0xEEF2F8, kPaper = 0xF6F8FC, kInk = 0x181C26;
constexpr uint32_t kOthers = 0x222222;
constexpr float kRow = 17;  // a line of one row

const char* kWindow = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw whw"><div class="talk"><ua-log id="talk" class="lines"><div class="line" data-for="l : talk"
  data-style-color="l.colour">{{l.text}}</div></ua-log>
<div id="pill" class="newer ctl" data-if="talk_newer != ''" data-event-click="talk_end()">{{talk_newer}}</div></div>
</body></rml>)RML";

std::string newOnes(int n) { return n ? std::to_string(n) + " new" : "end"; }

struct Talk {
    uikit::TalkView view;
    std::vector<talk::Line> lines;
    Rml::ElementDocument* d = nullptr;
    uint32_t ground = kCard, plain = kText;

    explicit Talk(int n) {
        rmlhost::context(1280, 720);
        std::string error;
        d = rmlhost::load(kWindow, [&](Rml::DataModelConstructor& m) { view.bind(m); }, 0, 0, &error);
        CHECK_EQ(error, std::string());
        CHECK(d != nullptr);
        for (int i = 0; i < n; ++i) lines.push_back({"TestHD : line " + std::to_string(i), kOthers});
        if (d) frame();
    }
    ~Talk() {
        if (d) rmlhost::close(d, true);
    }
    bool frame() {  // as a window does it: what is said now into the model, the layout after it
        const bool changed = view.frame(*d, lines, ground, plain, newOnes);
        rmlhost::update();
        return changed;
    }
    void say(const std::string& text, uint32_t rgb = kOthers) {
        lines.push_back({text, rgb});
        CHECK(frame());
        frame();  // the next picture: what the list tells of itself is known
    }
    Rml::Element* log() const { return d->GetElementById("talk"); }
    float below() const { return log()->GetScrollHeight() - log()->GetClientHeight() - log()->GetScrollTop(); }
    void back(float px) {  // scrolled as its bar does
        log()->SetScrollTop(log()->GetScrollTop() - px);
        rmlhost::update();
        frame();
    }
    static std::string wordsOf(Rml::Element* e) { return e ? std::string(e->GetInnerRML()) : std::string(); }
    // The lines in sight, whole
    std::vector<std::string> seen() const {
        std::vector<std::string> out;
        const float top = log()->GetAbsoluteOffset(Rml::BoxArea::Padding).y, h = log()->GetClientHeight();
        for (int i = 0; i < log()->GetNumChildren(); ++i) {
            Rml::Element* e = log()->GetChild(i);
            if (!e->IsVisible() || !e->IsClassSet("line")) continue;
            const float y = e->GetAbsoluteOffset(Rml::BoxArea::Border).y - top;
            if (y >= -0.5f && y + e->GetBox().GetSize(Rml::BoxArea::Border).y <= h + 0.5f) out.push_back(wordsOf(e));
        }
        return out;
    }
    std::string pill() const {
        Rml::Element* p = d->GetElementById("pill");
        return p && p->IsVisible() ? wordsOf(p) : std::string();
    }
};

}  // namespace

TEST(uikit_talk_stands_at_its_end_and_goes_on_with_it) {
    Talk t(40);
    if (!t.d) return;
    CHECK(t.log()->GetScrollHeight() > t.log()->GetClientHeight() + 20 * kRow);  // more than the window holds
    CHECK(std::fabs(t.below()) < 1);
    CHECK(!t.seen().empty() && t.seen().back() == "TestHD : line 39");
    CHECK_EQ(t.pill(), std::string());
    for (int i = 0; i < 5; ++i) {
        t.say("TestHD : and " + std::to_string(i));
        CHECK(!t.seen().empty() && t.seen().back() == "TestHD : and " + std::to_string(i));
    }
    CHECK_EQ(t.pill(), std::string());
}

// Its first picture already: the window opened on a talk of forty lines shows its end, not its beginning
TEST(uikit_talk_at_its_end_in_its_first_picture) {
    rmlhost::context(1280, 720);
    uikit::TalkView view;
    Rml::ElementDocument* d = rmlhost::load(kWindow, [&](Rml::DataModelConstructor& m) { view.bind(m); });
    CHECK(d != nullptr);
    if (!d) return;
    std::vector<talk::Line> lines(40, talk::Line{"TestHD : hello", kOthers});
    view.frame(*d, lines, kCard, kText, newOnes);
    rmlhost::update();  // one layout
    Rml::Element* log = d->GetElementById("talk");
    CHECK(log->GetScrollHeight() > log->GetClientHeight() + 20 * kRow);
    CHECK(std::fabs(log->GetScrollHeight() - log->GetClientHeight() - log->GetScrollTop()) < 1);
    rmlhost::close(d, true);
}

// Read back: what is read stays where it is, however many lines come; the pill counts them, pressed - the end again
TEST(uikit_talk_read_back_keeps_its_place) {
    Talk t(40);
    if (!t.d) return;
    t.back(10 * kRow);
    CHECK_EQ(t.pill(), std::string("end"));  // nothing came yet: the way back alone
    const std::vector<std::string> read = t.seen();
    CHECK(!read.empty() && read.back() == "TestHD : line 29");
    t.say("TestHD : one more");
    CHECK(t.seen() == read);
    CHECK_EQ(t.pill(), std::string("1 new"));
    t.say("TestHD : and one more");
    t.say("TestHD : and one more");
    CHECK(t.seen() == read);
    CHECK_EQ(t.pill(), std::string("3 new"));
    t.d->GetElementById("pill")->Click();
    t.frame();
    t.frame();
    CHECK(std::fabs(t.below()) < 1);
    CHECK(!t.seen().empty() && t.seen().back() == "TestHD : and one more");
    CHECK_EQ(t.pill(), std::string());
    t.say("TestHD : the next");  // and it goes on with it
    CHECK(!t.seen().empty() && t.seen().back() == "TestHD : the next");
    t.back(kRow);  // a line back is back too
    t.say("TestHD : one after it");
    CHECK(!t.seen().empty() && t.seen().back() == "TestHD : and one more");
}

// The pill comes and goes by the scroll alone, nothing said: the window is told once
TEST(uikit_talk_tells_of_the_pill) {
    Talk t(40);
    if (!t.d) return;
    CHECK(!t.frame());
    t.log()->SetScrollTop(0);
    rmlhost::update();
    CHECK(t.frame());
    CHECK(!t.frame());
    uikit::talkToEnd(*t.d);
    CHECK(t.frame());
    CHECK(!t.frame());
}

// Scrolled down by hand to the end: as if one never left it
TEST(uikit_talk_scrolled_down_again) {
    Talk t(40);
    if (!t.d) return;
    t.back(5 * kRow);
    t.say("TestHD : one more");
    CHECK_EQ(t.pill(), std::string("1 new"));
    t.back(-6 * kRow);
    CHECK(std::fabs(t.below()) < 1);
    CHECK_EQ(t.pill(), std::string());
    t.say("TestHD : the next");
    CHECK(!t.seen().empty() && t.seen().back() == "TestHD : the next");
    t.back(5 * kRow);
    CHECK_EQ(t.pill(), std::string("end"));  // the count begins anew
}

// One's own words (their colour the game's 0x007800): one has just said them, the end comes back with them
TEST(uikit_talk_ones_own_words_bring_the_end_back) {
    Talk t(40);
    if (!t.d) return;
    t.back(10 * kRow);
    t.lines.push_back({"mntrade : my answer", talk::kOwnWords});
    CHECK(t.frame());  // in this very picture
    CHECK(!t.seen().empty() && t.seen().back() == "mntrade : my answer");
    CHECK_EQ(t.pill(), std::string());
}

// The game's list is full (240 rows): the first ones go as the new come - they are counted all the same
TEST(uikit_talk_counts_what_came_when_the_first_ones_go) {
    Talk t(60);
    if (!t.d) return;
    t.back(10 * kRow);
    for (int i = 0; i < 3; ++i) {
        t.lines.erase(t.lines.begin());
        t.say("TestHD : new " + std::to_string(i));
    }
    CHECK_EQ(t.pill(), std::string("3 new"));
}

// A few lines: from the top, as the game's window has them, no bar and no pill
TEST(uikit_talk_of_a_few_lines) {
    Talk t(3);
    if (!t.d) return;
    CHECK_EQ(t.seen().size(), size_t(3));
    CHECK(std::fabs(t.log()->GetScrollTop()) < 0.5f);
    CHECK_EQ(t.pill(), std::string());
    Talk none(0);
    CHECK(none.d && none.pill().empty());
}

// A line longer than the window goes on in its next row, one word of it longer than the window too - nothing past the
// edge; its whole width is used (the game's own rows took half of it)
TEST(uikit_talk_a_long_line_goes_on) {
    Talk t(0);
    if (!t.d) return;
    std::string words = "TestHD :", word(160, 'w');
    for (int i = 0; i < 30; ++i) words += " words";
    t.lines = {{words, kOthers}, {"TestHD : " + word, kOthers}, {"TestHD : ok", kOthers}};
    t.frame();
    Rml::Element* log = t.log();
    CHECK(log->GetScrollWidth() <= log->GetClientWidth() + 0.5f);
    std::vector<Rml::Vector2f> sizes;
    for (int i = 0; i < log->GetNumChildren(); ++i)
        if (Rml::Element* e = log->GetChild(i); e->IsVisible() && e->IsClassSet("line"))
            sizes.push_back(e->GetBox().GetSize());
    CHECK_EQ(sizes.size(), size_t(3));
    if (sizes.size() != 3) return;
    CHECK(sizes[0].y >= 2 * kRow - 0.5f && sizes[1].y >= 2 * kRow - 0.5f && std::fabs(sizes[2].y - kRow) < 1);
    CHECK(sizes[0].x > 0.9f * (log->GetClientWidth() - 24));
}

// Another partner's talk in the same document (a card closed, one opened in its place): from its end, nothing new
TEST(uikit_talk_another_in_its_place) {
    Talk t(40);
    if (!t.d) return;
    t.back(10 * kRow);
    t.say("TestHD : one more");
    uikit::talkToEnd(*t.d);
    t.lines.clear();
    for (int i = 0; i < 50; ++i) t.lines.push_back({"Kafra : hi " + std::to_string(i), kOthers});
    CHECK(t.frame());
    t.frame();
    CHECK(!t.seen().empty() && t.seen().back() == "Kafra : hi 49");
    CHECK_EQ(t.pill(), std::string());
    t.lines.clear();  // one with nothing said yet
    CHECK(t.frame());
    CHECK(t.seen().empty() && t.pill().empty());
}

// The colours made for the ground they stand on; the theme changed - made again, though nothing was said
TEST(uikit_talk_colours_by_its_ground) {
    Talk t(1);
    if (!t.d) return;
    t.say("mntrade : hello", talk::kOwnWords);
    const auto colourOf = [&](const char* text) {
        for (int i = 0; i < t.log()->GetNumChildren(); ++i)
            if (Rml::Element* e = t.log()->GetChild(i); e->IsVisible() && Talk::wordsOf(e) == text)
                return e->GetComputedValues().color();
        return Rml::Colourb(1, 2, 3, 4);
    };
    CHECK(colourOf("TestHD : line 0") == Rml::Colourb(0xEE, 0xF2, 0xF8));
    CHECK(colourOf("mntrade : hello") == Rml::Colourb(0x3D, 0xA0, 0x38));
    CHECK(!t.frame());  // nothing new: nothing told
    t.ground = kPaper, t.plain = kInk;
    CHECK(t.frame());
    CHECK(colourOf("TestHD : line 0") == Rml::Colourb(0x18, 0x1C, 0x26));
    CHECK(colourOf("mntrade : hello") == Rml::Colourb(0x00, 0x78, 0x00));
    t.plain = 0x223344;
    CHECK(t.frame());
    CHECK(colourOf("TestHD : line 0") == Rml::Colourb(0x22, 0x33, 0x44));
    t.ground = kCard;
    CHECK(t.frame());
    CHECK(colourOf("mntrade : hello") == Rml::Colourb(0x3D, 0xA0, 0x38));
}

// The wheel over it: read back and down again
TEST(uikit_talk_by_the_wheel) {
    Talk t(40);
    if (!t.d) return;
    Rml::Context* c = t.d->GetContext();
    c->SetDefaultScrollBehavior(Rml::ScrollBehavior::Instant, 1);  // the host's clock stands
    const Rml::Vector2f at = t.log()->GetAbsoluteOffset(Rml::BoxArea::Border);
    c->ProcessMouseMove(int(at.x) + 30, int(at.y) + 30, 0);
    c->ProcessMouseWheel(-1.0f, 0);
    t.frame();
    t.frame();
    CHECK(t.below() > kRow);
    CHECK_EQ(t.pill(), std::string("end"));
    for (int i = 0; i < 5; ++i) c->ProcessMouseWheel(1.0f, 0);
    t.frame();
    t.frame();
    CHECK(std::fabs(t.below()) < 1);
    CHECK_EQ(t.pill(), std::string());
    c->ProcessMouseLeave();
    c->SetDefaultScrollBehavior(Rml::ScrollBehavior::Smooth, 1);
}

// Out of sight while the talk went on, shown again: its end
TEST(uikit_talk_hidden_and_shown) {
    Talk t(40);
    if (!t.d) return;
    t.d->Hide();
    for (int i = 0; i < 10; ++i) {
        t.lines.push_back({"TestHD : meanwhile " + std::to_string(i), kOthers});
        t.frame();
    }
    t.d->Show(Rml::ModalFlag::None, Rml::FocusFlag::None);
    t.frame();
    t.frame();
    CHECK(!t.seen().empty() && t.seen().back() == "TestHD : meanwhile 9");
    CHECK_EQ(t.pill(), std::string());
}
