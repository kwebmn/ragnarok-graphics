#pragma once
#include <RmlUi/Core.h>

#include <type_traits>
#include <utility>
#include <vector>

namespace uagfx::uikit {

// 3.0.29-beta.51 (the audit 31.12, task 16): a live window's model told to its markup and kept in step with the game.
// Every window spelled it out by itself: 116 lists of members, 117 events, each value compared by a line of its own.

template <class Row>
void members(Rml::StructHandle<Row>&) {}
template <class Row, class Member, class... Rest>
void members(Rml::StructHandle<Row>& h, const char* name, Member Row::*at, Rest... rest) {
    h.RegisterMember(name, at);
    members(h, rest...);
}
// A list the markup walks (data-for): what a row of it has, by the names the markup calls it -
// rows<Person>(m, "name", &Person::name, "level", &Person::level)
template <class Row, class... Names>
void rows(Rml::DataModelConstructor& m, Names... names) {
    if (auto h = m.RegisterStruct<Row>()) members(h, names...);
    m.RegisterArray<std::vector<Row>>();
}

// An event of the markup's: fn(), fn(int) or fn(int, int), the event itself before the numbers when it looks at that -
// by what it takes; given fewer numbers than that, it is not called
template <class Fn>
void on(Rml::DataModelConstructor& m, const char* event, Fn fn) {
    m.BindEventCallback(event, [fn](Rml::DataModelHandle, Rml::Event& e, const Rml::VariantList& given) {
        const auto number = [&given](size_t i) { return given[i].Get<int>(); };
        if constexpr (std::is_invocable_v<Fn>) {
            fn();
        } else if constexpr (std::is_invocable_v<Fn, int>) {
            if (given.size() > 0) fn(number(0));
        } else if constexpr (std::is_invocable_v<Fn, int, int>) {
            if (given.size() > 1) fn(number(0), number(1));
        } else if constexpr (std::is_invocable_v<Fn, Rml::Event&>) {
            fn(e);
        } else if constexpr (std::is_invocable_v<Fn, Rml::Event&, int>) {
            if (given.size() > 0) fn(e, number(0));
        } else {
            if (given.size() > 1) fn(e, number(0), number(1));
        }
    });
}

// A value of the model put in its place, the document (win/uaui Doc) told by its name when it is another
template <class Doc, class T, class U>
bool put(Doc& doc, const char* name, T& to, U&& now) {
    if (to == now) return false;
    to = std::forward<U>(now);
    doc.dirty(name);
    return true;
}

// The whole of a model said anew, the document told when anything of it is another
template <class Doc, class Model>
bool whole(Doc& doc, Model& to, Model now) {
    if (to == now) return false;
    to = std::move(now);
    doc.dirtyAll();
    return true;
}

// Several of them, the document told once of all when any is another: Values(doc)(title, t.title)(hint, t.hint)
template <class Doc>
class Values {
public:
    explicit Values(Doc& doc) : doc_(doc) {}
    Values(const Values&) = delete;
    ~Values() {
        if (changed_) doc_.dirtyAll();
    }
    template <class T, class U>
    Values& operator()(T& to, U&& now) {
        if (!(to == now)) to = std::forward<U>(now), changed_ = true;
        return *this;
    }
    bool changed() const { return changed_; }

private:
    Doc& doc_;
    bool changed_ = false;
};

}  // namespace uagfx::uikit
