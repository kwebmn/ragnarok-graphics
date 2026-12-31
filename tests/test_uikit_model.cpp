// 3.0.29-beta.51 (the audit 31.12, task 16): what every live window told its model by itself (uikit/model) - its rows,
// its events by the numbers they take, a value put in place and the document told of it only when it is another
#include "uikit/model.hpp"

#include <string>
#include <vector>

#include "rml_host.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

struct Person {
    Rml::String name;
    int level = 0;
    bool online = false;
};

struct Told {  // a document's two ways of being told
    std::vector<std::string> names;
    int all = 0;
    void dirty(const char* name) { names.push_back(name); }
    void dirtyAll() { ++all; }
};

Rml::Element* first(Rml::ElementDocument* d, const char* selector, int i = 0) {
    Rml::ElementList l;
    d->QuerySelectorAll(l, selector);
    return i < int(l.size()) ? l[size_t(i)] : nullptr;
}

}  // namespace

TEST(uikit_model_rows_and_events_by_what_they_take) {
    std::vector<Person> people = {{"Loomin", 99, true}, {"Kafra", 12, false}};
    int none = 0, one = -1, at = -1, to = -1, withEvent = -1;
    std::string kind, error;
    Rml::ElementDocument* d = rmlhost::load(
        R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head><body class="lw">
<div class="p" data-for="p, i : people" data-class-on="p.online" data-event-click="one(i)">{{p.name}} {{p.level}}</div>
<div id="none" data-event-click="none()">x</div><div id="two" data-event-click="two(3, 5)">x</div>
<div id="few" data-event-click="two(3)">x</div><div id="looks" data-event-click="looks(7)">x</div>
<div id="nothing" data-event-click="one()">x</div></body></rml>)RML",
        [&](Rml::DataModelConstructor& m) {
            uikit::rows<Person>(m, "name", &Person::name, "level", &Person::level, "online", &Person::online);
            m.Bind("people", &people);
            uikit::on(m, "none", [&] { ++none; });
            uikit::on(m, "one", [&](int i) { one = i; });
            uikit::on(m, "two", [&](int a, int b) { at = a, to = b; });
            uikit::on(m, "looks", [&](Rml::Event& e, int i) { kind = e.GetType(), withEvent = i; });
        },
        0, 0, &error);
    CHECK_EQ(error, std::string());
    CHECK(first(d, ".p", 1) && first(d, ".p", 1)->GetInnerRML() == "Kafra 12");
    CHECK(first(d, ".p", 0)->IsClassSet("on") && !first(d, ".p", 1)->IsClassSet("on"));
    first(d, ".p", 1)->Click();
    CHECK_EQ(one, 1);
    first(d, "#none")->Click();
    CHECK_EQ(none, 1);
    first(d, "#two")->Click();
    CHECK(at == 3 && to == 5);
    at = to = -1, one = -1;
    first(d, "#few")->Click();  // fewer numbers than it takes: not called
    first(d, "#nothing")->Click();
    CHECK(at == -1 && to == -1 && one == -1);
    first(d, "#looks")->Click();
    CHECK(withEvent == 7 && kind == "click");
    rmlhost::close(d);
}

TEST(uikit_model_told_only_of_another_value) {
    Told doc;
    Rml::String title = "a";
    int count = 1;
    CHECK(!uikit::put(doc, "title", title, "a") && doc.names.empty());
    CHECK(uikit::put(doc, "title", title, "b") && title == "b");
    CHECK(doc.names.size() == 1 && doc.names[0] == "title" && doc.all == 0);
    uikit::Values(doc)(title, "b")(count, 1);
    CHECK_EQ(doc.all, 0);
    uikit::Values(doc)(title, "c")(count, 2);  // two of them: told once, at the end
    CHECK(doc.all == 1 && title == "c" && count == 2);
    {
        uikit::Values v(doc);
        v(count, 3);
        CHECK_EQ(doc.all, 1);
        CHECK(v.changed());
    }
    CHECK(doc.all == 2 && count == 3);
}
