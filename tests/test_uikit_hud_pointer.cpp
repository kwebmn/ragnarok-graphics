// 3.0.29-beta.86: a panel takes the pointer where it says or does something and lets it through its empty room - the
// room the buffs' tip had been given took the clicks at the world, the low HP warning took them while not seen, and a
// click on «+1 skill point» was the click of the line under it. By the panels' own markups, their bindings taken out
#include <cstdio>
#include <fstream>
#include <initializer_list>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <utility>

#include "client_markups.hpp"
#include "rml_host.hpp"
#include "test.hpp"

namespace {

Rml::ElementDocument* real(const std::string& source) {
    for (const clientmarkups::Markup& m : clientmarkups::all())
        if (m.name == source) {
            std::string err;
            Rml::ElementDocument* d = rmlhost::load(m.rml, [](Rml::DataModelConstructor&) {}, 0, 0, &err);
            CHECK(d && err.empty());
            return d;
        }
    CHECK(false);
    return nullptr;
}

using Props = std::initializer_list<std::pair<const char*, const char*>>;
Rml::Element* put(Rml::Element* e, Props props) {
    CHECK(e != nullptr);
    if (e)
        for (const auto& [name, value] : props) e->SetProperty(name, value);
    return e;
}

// Null where nothing of ours is - the library gives its own root element there
Rml::Element* under(float x, float y) {
    Rml::Element* e = rmlhost::context()->GetElementAtPoint({x, y});
    return e && e->GetOwnerDocument() ? e : nullptr;
}

bool within(const Rml::Element* e, const Rml::Element* of) {
    while (e && e != of) e = e->GetParentNode();
    return e != nullptr;
}

Rml::Vector2f middle(Rml::Element* e) {
    return e->GetAbsoluteOffset(Rml::BoxArea::Border) + e->GetBox().GetSize(Rml::BoxArea::Border) / 2;
}

}  // namespace

TEST(uikit_buffs_let_the_pointer_through_their_empty_room) {
    Rml::ElementDocument* d = real("buff_column");
    if (!d) return;
    put(d, {{"width", "300px"}, {"height", "400px"}});
    Rml::Element* toggle = put(d->QuerySelector(".toggle"), {{"left", "268px"}, {"top", "0px"}, {"width", "22px"},
                                                             {"height", "22px"}});
    Rml::Element* slot = d->QuerySelector(".slot");
    put(d->QuerySelector(".slot .icon"), {{"left", "260px"}, {"top", "30px"}, {"width", "36px"}, {"height", "36px"}});
    Rml::Element* more = put(d->QuerySelector(".more"), {{"left", "260px"}, {"top", "370px"}, {"width", "36px"},
                                                         {"height", "20px"}});
    rmlhost::update();
    CHECK(within(under(278, 50), slot) && within(under(278, 10), toggle) && within(under(278, 380), more));
    CHECK(under(40, 200) == nullptr);  // left of the icons: the world's
    CHECK(under(278, 200) == nullptr);
    rmlhost::close(d, true);
}

// Every element of the block's markup with an event of the pointer's, by its class: a new button forgotten in the
// styles would be a dead one
TEST(uikit_character_block_what_answers_is_reached) {
    std::stringstream text;
    text << std::ifstream(std::string(UAGFX_SOURCE_DIR) + "/src/win/char_block.cpp").rdbuf();
    const std::string source = text.str();
    const size_t from = source.find("R\"RML("), to = source.find(")RML\"", from);
    CHECK(from != std::string::npos && to != std::string::npos);
    if (to == std::string::npos) return;
    const std::string rml = source.substr(from, to - from);
    static const std::regex tag(R"re(<(div|span|img|ua-ring)((\s+[a-z-]+="[^"]*")*)\s*/?>)re"),
        cls(R"re(\sclass="([^"]*)")re");
    std::set<std::string> answering;
    size_t events = 0;
    for (std::sregex_iterator it(rml.begin(), rml.end(), tag), end; it != end; ++it) {
        const std::string its = (*it)[2];
        if (its.find("data-event-click") == std::string::npos && its.find("data-event-mouseover") == std::string::npos)
            continue;
        ++events;
        std::smatch of;
        CHECK(std::regex_search(its, of, cls));
        answering.insert(of[1]);
    }
    size_t written = 0;  // none of them passed over by the pattern
    for (size_t at = rml.find("data-event-mouseover"); at != std::string::npos; at = rml.find("data-event-m", at + 20))
        written += rml.compare(at, 20, "data-event-mouseover") == 0;
    CHECK_EQ(events, written);
    CHECK(answering.size() >= 7);
    for (std::string one : answering) {
        if (one == "chip") one += " btn";  // one that opens nothing lets the line under it say its words
        std::string err;
        Rml::ElementDocument* d = rmlhost::load(
            "<rml><head><link type=\"text/rcss\" href=\"uaui:theme.rcss\"/></head><body class=\"cb\" style=\"width: "
            "372px; height: 312px; font-size: 14px;\"><div id=\"it\" class=\"" + one + "\" style=\"position: absolute; "
            "left: 20px; top: 20px; width: 60px; height: 30px;\"></div></body></rml>",
            [](Rml::DataModelConstructor&) {}, 0, 0, &err);
        CHECK(d && err.empty());
        if (!d) return;
        rmlhost::update();
        const bool reached = under(50, 35) == d->GetElementById("it");
        if (!reached) std::printf("not reached: %s\n", one.c_str());
        CHECK(reached);
        rmlhost::close(d, true);
    }
}

TEST(uikit_character_block_what_takes_the_pointer) {
    Rml::ElementDocument* d = real("char_block");
    if (!d) return;
    put(d, {{"width", "372px"}, {"height", "312px"}, {"font-size", "14px"}});
    Rml::ElementList zones, chips;
    d->QuerySelectorAll(zones, ".zone");
    d->QuerySelectorAll(chips, ".chip");
    CHECK(zones.size() == 8 && chips.size() == 2);
    if (zones.size() != 8 || chips.size() != 2) return rmlhost::close(d, true);
    put(zones[0], {{"width", "372px"}, {"height", "312px"}});  // the whole block's
    put(d->QuerySelector(".warnroom"), {{"top", "320px"}});
    chips[1]->SetClass("btn", true);  // «+1 skill point»
    rmlhost::update();
    const Rml::Vector2f chip = middle(chips[1]);
    CHECK(chip.y > 70 && chip.y < 90 && within(under(chip.x, chip.y), chips[1]));
    Rml::Element* line = under(300, chip.y);  // the same line beside it: the free points' zone
    CHECK(line && line->IsClassSet("zone") && line != zones[0]);
    CHECK(under(168, 19) == zones[0]);  // the small view's HP bar: the block's tip comes there too
    CHECK(under(10, 330) == nullptr);   // under the block, where the low HP warning waits unseen
    // folded to the living circle, which lets everything through: the block's zone over it, all of its round
    CHECK(zones[7]->IsClassSet("circle"));
    put(zones[7], {{"width", "98px"}, {"height", "98px"}});
    rmlhost::update();
    for (const float at : {31.0f, 49.0f, 80.0f}) CHECK(under(at, at) == zones[7]);
    rmlhost::close(d, true);
}

// 3.0.29-beta.91 (seen live: «! Low HP · 19 %» stood out of its plate under the block folded to its circle)
TEST(uikit_character_block_the_low_hp_words_within_their_plate) {
    Rml::ElementDocument* d = real("char_block");
    if (!d) return;
    Rml::Element* warning = d->GetElementById("warning");
    CHECK(warning != nullptr);
    if (!warning) return rmlhost::close(d, true);
    for (const char* width : {"62px", "98px", "372px"})
        for (const char* words : {"! Low HP \xC2\xB7 9 %", "! \xD0\x9C\xD0\xB0\xD0\xBB\xD0\xBE HP \xC2\xB7 24 %"}) {
            put(d, {{"width", width}, {"height", "63px"}, {"font-size", "14px"}});
            warning->SetInnerRML(words);
            rmlhost::update();
            const Rml::Box& box = warning->GetBox();
            const float long_ = float(Rml::ElementUtilities::GetStringWidth(warning, Rml::String(words)));
            CHECK(long_ > 60 && box.GetSize(Rml::BoxArea::Content).x >= long_ - 0.5f);
            CHECK(box.GetSize(Rml::BoxArea::Border).x < long_ + 30);  // and no wider than they need
            CHECK(box.GetSize(Rml::BoxArea::Border).y == 30);
        }
    rmlhost::close(d, true);
}
