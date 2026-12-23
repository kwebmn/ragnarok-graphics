#include <string>
#include <vector>

#include "core/ui_theme.hpp"
#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/restyle.hpp"

using namespace uagfx;

namespace {

const char* kWords = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/>
<style>.own { width: 7px; }</style></head><body class="sh"><div class="own">word</div></body></rml>)RML";

}  // namespace

// R-YEHSBF: the theme changed with some seventy documents made - its style sheet parsed again for each of them, the
// game still for a second and a half
TEST(uikit_restyle_reads_the_theme_once) {
    const uitheme::Theme dark = uitheme::themeFor(uitheme::Look{}, uitheme::Group::Windows);
    uitheme::Look lightLook;
    lightLook.tone = uitheme::Tone::Light;
    const uitheme::Theme light = uitheme::themeFor(lightLook, uitheme::Group::Windows);
    rmlhost::theme(&dark);
    std::vector<Rml::ElementDocument*> docs;
    for (int i = 0; i < 5; ++i) docs.push_back(rmlhost::load(kWords, nullptr));
    for (Rml::ElementDocument* d : docs) CHECK(d != nullptr);
    rmlhost::update();
    const auto colour = [](Rml::ElementDocument* d) { return d->GetFirstChild()->GetComputedValues().color(); };
    const Rml::Colourb was = colour(docs[0]);
    rmlhost::theme(&light);
    const int before = rmlhost::themeReads();
    uikit::restyle(docs);
    rmlhost::update();
    CHECK_EQ(rmlhost::themeReads() - before, 1);
    for (Rml::ElementDocument* d : docs) {
        CHECK(colour(d) == colour(docs[0]) && colour(d) != was);
        CHECK(d->GetFirstChild()->GetBox().GetSize().x == 7);  // its own sheet over the theme's, read again too
    }
    // and back: nothing of the last change kept
    rmlhost::theme(&dark);
    uikit::restyle(docs);
    rmlhost::update();
    CHECK_EQ(rmlhost::themeReads() - before, 2);
    for (Rml::ElementDocument* d : docs) CHECK(colour(d) == was);
    for (Rml::ElementDocument* d : docs) rmlhost::close(d);
    rmlhost::theme(nullptr);
}
