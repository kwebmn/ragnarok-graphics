// 3.0.25-beta.1 (players' logs: «RmlUi warns: Could not get value from data variable 'words[6].x'» - the minimap's
// words, «'buttons[0].main'» - the message box's buttons, boxes, cards and tooltip lines the same): RmlUi's «data-for»
// view and the views on the copies it makes stand at one depth of the tree (the copies are its element's brothers),
// and they had one sort order - which of them RmlUi updated first came from where they lay in memory. A copy whose row
// was gone had its own views read that row before the «data-for» view took the copy away. RmlUi patched
// (third_party/rmlui DataViewFor): the «data-for» view first among the views at its depth
#include <cstdlib>
#include <string>
#include <vector>

#include "rml_host.hpp"
#include "test.hpp"

namespace {

struct ForRow {
    float x = 0;
    Rml::String cls, text;
    bool main = false;
};

std::vector<ForRow> forRows(int n) {
    std::vector<ForRow> out;
    for (int i = 0; i < n; ++i) {
        ForRow r;
        r.x = float(10 * i), r.cls = "row", r.text = "row " + std::to_string(i), r.main = i == 0;
        out.push_back(r);
    }
    return out;
}

}  // namespace

TEST(rml_data_for_takes_a_gone_row_away_before_its_views_read_it) {
    static std::vector<ForRow> rows;
    rows.clear();
    // blocks of the small sizes held while the document is made and given back before its copies are: the copies'
    // views then lie in memory below the «data-for» view - the order in which RmlUi read the gone rows
    std::vector<void*> held;
    for (int round = 0; round < 32; ++round)
        for (size_t size = 16; size <= 512; size += 16) held.push_back(std::malloc(size));
    Rml::ElementDocument* doc = rmlhost::load(
        R"(<rml><head></head><body>
<div data-for="t : rows" data-style-left="t.x + 'px'" data-attr-class="t.cls" data-class-main="t.main">{{t.text}}</div>
</body></rml>)",
        [](Rml::DataModelConstructor& m) {
            if (auto s = m.RegisterStruct<ForRow>()) {
                s.RegisterMember("x", &ForRow::x);
                s.RegisterMember("cls", &ForRow::cls);
                s.RegisterMember("text", &ForRow::text);
                s.RegisterMember("main", &ForRow::main);
            }
            m.RegisterArray<std::vector<ForRow>>();
            m.Bind("rows", &rows);
        });
    for (void* p : held) std::free(p);
    CHECK(doc != nullptr);
    if (!doc) return;
    const size_t before = rmlhost::log().size();
    for (int round = 0; round < 8; ++round) {  // rows come and go, as the minimap's words under the cursor
        rows = forRows(2 + round % 2);
        rmlhost::update();
        rows = forRows(1);
        rmlhost::update();
    }
    const std::string said = rmlhost::log().substr(before);
    CHECK_EQ(said.find("Could not get value from data variable"), std::string::npos);
    CHECK_EQ(said.find("Data array index out of bounds"), std::string::npos);
    Rml::ElementList shown;
    doc->GetElementsByClassName(shown, "row");
    CHECK_EQ(shown.size(), size_t(1));  // the copies of the gone rows taken away
    rmlhost::close(doc);
}
