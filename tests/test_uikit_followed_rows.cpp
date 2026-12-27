// 3.0.27-beta.86 (F209, F212): the windows whose own pad handler walks their rows (a shop's things, a choice, the
// friends): the row it stands on is brought into its list's sight, and in the shops - where nothing told it since their
// windows went live in 3.0.18 - the gold ring stands round it. Their own markup, their own selectors (read from the
// sources), each list with twenty rows
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "client_markups.hpp"
#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/in_sight.hpp"

using namespace uagfx;

namespace {

std::string source(const std::string& file) {
    std::ifstream in(std::string(UAGFX_SOURCE_DIR) + "/src/" + file);
    std::stringstream all;
    all << in.rdbuf();
    return all.str();
}

struct Followed {
    const char *part, *markup;  // the window's file; the one its markup stands in
    int lists;
    bool ringed;  // nothing else tells which row it is
};
const Followed kWindows[] = {{"vend_shop", "vend_shop", 1, true},    {"vend_setup", "vend_setup", 2, true},
                             {"pick_card", "pick_card", 1, false},   {"server_card", "server_card", 1, false},
                             {"social_card", "social_live", 1, false}};

}  // namespace

TEST(uikit_followed_rows_of_every_window_with_a_pad_of_its_own) {
    static const std::regex call(R"re(live\.follow\(\s*"([^"]+)",([^;]*);)re");
    const std::vector<clientmarkups::Markup> markups = clientmarkups::all();
    for (const Followed& w : kWindows) {
        const std::string text = source(std::string("win/") + w.part + ".cpp");
        std::set<std::string> lists;
        for (std::sregex_iterator it(text.begin(), text.end(), call), end; it != end; ++it) {
            const std::string rows = (*it)[1];
            lists.insert(rows);
            CHECK_EQ((*it)[2].str().find("true") != std::string::npos, w.ringed);
            for (const clientmarkups::Markup& m : markups) {
                if (m.name != w.markup) continue;
                rmlhost::context(1280, 720);
                std::string error;
                Rml::ElementDocument* d = rmlhost::load(m.rml, nullptr, 0, 0, &error);
                CHECK_EQ(error, std::string());
                if (!d) continue;
                Rml::ElementList found;
                d->QuerySelectorAll(found, rows);
                if (found.size() != 1) std::printf("  %s: %zu of %s\n", w.part, found.size(), rows.c_str());
                CHECK_EQ(int(found.size()), 1);
                if (found.size() == 1) {
                    Rml::Element* list = found[0]->GetParentNode();
                    while (list && !list->IsClassSet("list")) list = list->GetParentNode();
                    CHECK(list != nullptr);
                    Rml::Element* copied = found[0];
                    while (list && copied->GetParentNode() != list) copied = copied->GetParentNode();
                    for (int i = 0; list && i < 19; ++i) list->AppendChild(copied->Clone());
                    rmlhost::update();
                    CHECK_EQ(int(uikit::shownOf(*d, rows.c_str()).size()), 20);
                    panel::Box at;
                    CHECK(uikit::placeOf(*d, rows.c_str(), 0, at));
                    CHECK(!uikit::placeOf(*d, rows.c_str(), 19, at));  // twenty are more than it shows
                    uikit::Follower follower;
                    for (const int row : {19, 7, 0}) {
                        follower.frame(*d, rows.c_str(), row, "it");
                        rmlhost::frame();
                        CHECK(uikit::placeOf(*d, rows.c_str(), row, at));
                        const Rml::Vector2f from =
                            list->GetAbsoluteOffset(Rml::BoxArea::Padding) - d->GetAbsoluteOffset(Rml::BoxArea::Border);
                        CHECK(at.y >= from.y - 0.6f && at.y + at.h <= from.y + list->GetClientHeight() + 0.6f);
                    }
                }
                rmlhost::close(d, true);
            }
        }
        if (int(lists.size()) != w.lists) std::printf("  %s: %zu lists followed\n", w.part, lists.size());
        CHECK_EQ(int(lists.size()), w.lists);
    }
}

// The windows whose handler only stepped from button to button (the pet's four, the whisper's three switches), with
// nothing drawn round the one it stood on: the walk of every window does it, its ring seen
TEST(uikit_no_pad_handler_walks_buttons_unseen) {
    const std::string runtime = source("pad/win/runtime.cpp");
    CHECK(runtime.find("walkPad(") != std::string::npos);
    for (const char* gone : {"petPad", "whisperSetupPad"}) CHECK(runtime.find(gone) == std::string::npos);
    for (const char* part : {"pet_card", "whisper_setup"})
        CHECK(source(std::string("win/") + part + ".cpp").find("padCommand") == std::string::npos);
}
