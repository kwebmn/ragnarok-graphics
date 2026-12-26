#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/applying.hpp"
#include "uikit/laid_out.hpp"

using namespace uagfx;

namespace {

// A card as the message box's: its words wrap at its width, its buttons' rows from a list
const char* kCard = R"(<rml><head><style>
body { position: absolute; width: 200px; font-size: 10px; }
.msg { display: block; }
.row { display: block; height: 30px; }
</style></head><body><div class="msg">{{message}}</div><div class="row" data-for="r : rows">{{r}}</div></body></rml>)";

struct Card {
    Rml::String message = "short";
    std::vector<Rml::String> rows;
    Rml::DataModelHandle model;
    Rml::ElementDocument* doc = nullptr;
    int read = 0, unguarded = 0;  // how often the model's words were read, and how often with no Applying held

    Card() {
        std::string error;
        doc = rmlhost::load(kCard, [this](Rml::DataModelConstructor& m) {
            m.RegisterArray<std::vector<Rml::String>>();
            m.BindFunc("message", [this](Rml::Variant& v) {
                ++read;
                if (!uikit::applying()) ++unguarded;
                v = message;
            });
            m.Bind("rows", &rows);
            model = m.GetModelHandle();
        }, 0, 0, &error);
        CHECK_EQ(error, std::string());
    }
    ~Card() { rmlhost::close(doc); }
    int height() const { return int(doc->GetBox().GetSize(Rml::BoxArea::Border).y); }
    void say(const char* words, size_t buttons) {
        message = words;
        rows.assign(buttons, "OK");
        model.DirtyAllVariables();
    }
};

const char* kLong = "a message of many words that wraps at the card's width into several lines of its own, one after "
                    "another, as the server's longer answers do";

}  // namespace

TEST(rml_a_card_shown_with_new_words_has_its_size_at_once) {
    Card c;
    if (!c.doc) return;
    const int shortOne = c.height();
    CHECK(shortOne > 0);
    c.doc->Hide();
    rmlhost::frame();
    c.say(kLong, 2);  // the words of this frame
    c.read = c.unguarded = 0;
    uikit::showLaid(*c.doc, c.model);
    CHECK(c.read > 0);
    CHECK_EQ(c.unguarded, 0);  // what the values change in the elements is not taken for a person's hand
    const int asked = c.height();  // what its part places it by
    const rmlhost::Work work = rmlhost::frame();
    CHECK_EQ(asked, c.height());        // and what is drawn at the frame's end: no jump in the next one
    CHECK(asked >= shortOne + 60 + 24);  // two rows of buttons, two lines more at least
    CHECK_EQ(work.measured, work.words);  // laid out once: measured again at the frame's end only as they are drawn
    CHECK(c.doc->IsVisible());
}

TEST(rml_a_card_with_its_words_changed_while_shown) {
    Card c;
    if (!c.doc) return;
    c.say(kLong, 1);
    c.read = c.unguarded = 0;
    uikit::layAgain(*c.doc, c.model);
    CHECK(c.read > 0);
    CHECK_EQ(c.unguarded, 0);
    const int tall = c.height();
    const rmlhost::Work work = rmlhost::frame();
    CHECK_EQ(work.measured, work.words);
    CHECK_EQ(tall, c.height());
    c.say("short", 0);  // and shorter again
    uikit::layAgain(*c.doc, c.model);
    const int low = c.height();
    rmlhost::frame();
    CHECK_EQ(low, c.height());
    CHECK(tall >= low + 30 + 24);
}
