#include "uikit/in_sight.hpp"

#include <algorithm>

namespace uagfx::uikit {
namespace {

// The list an element scrolls in: the nearest box round it that has more than it shows; null - none
Rml::Element* listOf(Rml::Element& e) {
    Rml::Element* parent = e.GetParentNode();
    return parent ? parent->GetClosestScrollableContainer() : nullptr;
}

// The box it would scroll in, whether or not it has more than it shows
Rml::Element* paneOf(Rml::Element& e) {
    for (Rml::Element* p = e.GetParentNode(); p; p = p->GetParentNode()) {
        const Rml::Style::Overflow way = p->GetComputedValues().overflow_y();
        if (way == Rml::Style::Overflow::Auto || way == Rml::Style::Overflow::Scroll) return p;
    }
    return nullptr;
}

// The lists scroll up and down only (core/ui_theme_css)
bool middleIn(Rml::Element& e, Rml::Element& list) {
    const float y = e.GetAbsoluteOffset(Rml::BoxArea::Border).y + e.GetBox().GetSize(Rml::BoxArea::Border).y / 2 -
                    list.GetAbsoluteOffset(Rml::BoxArea::Padding).y;
    return y >= 0 && y <= list.GetClientHeight();
}

}  // namespace

std::vector<Rml::Element*> shownOf(Rml::Element& root, const char* selector) {
    Rml::ElementList found;
    root.QuerySelectorAll(found, selector);
    std::vector<Rml::Element*> out;
    for (Rml::Element* e : found) {
        const Rml::Vector2f size = e->GetBox().GetSize(Rml::BoxArea::Border);
        if (size.x > 0 && size.y > 0 && e->IsVisible(true)) out.push_back(e);
    }
    return out;
}

std::vector<padnav::Target> targetsOf(Rml::Element& root, const char* selector) {
    std::vector<padnav::Target> out;
    std::vector<Rml::Element*> lists;
    const Rml::Vector2f origin = root.GetAbsoluteOffset(Rml::BoxArea::Border);
    for (Rml::Element* e : shownOf(root, selector)) {
        const Rml::Vector2f at = e->GetAbsoluteOffset(Rml::BoxArea::Border) - origin;
        const Rml::Vector2f size = e->GetBox().GetSize(Rml::BoxArea::Border);
        padnav::Target t{panel::Box{at.x, at.y, size.x, size.y}, 0, true, e, e->IsClassSet("x")};
        if (Rml::Element* list = paneOf(*e)) {
            const auto known = std::find(lists.begin(), lists.end(), list);
            t.list = int(known - lists.begin()) + 1;
            if (known == lists.end()) lists.push_back(list);
            t.seen = list != listOf(*e) || middleIn(*e, *list);
        }
        out.push_back(t);
    }
    return out;
}

bool bringInSight(Rml::Element& e) {
    Rml::Element* list = listOf(e);
    if (!list) return false;
    const float was = list->GetScrollTop();
    e.ScrollIntoView(Rml::ScrollIntoViewOptions(Rml::ScrollAlignment::Nearest, Rml::ScrollAlignment::Nearest));
    return list->GetScrollTop() != was;
}

bool placeOf(Rml::Element& root, const char* rows, int chosen, panel::Box& out) {
    if (chosen < 0) return false;
    const std::vector<padnav::Target> t = targetsOf(root, rows);
    if (chosen >= int(t.size()) || !t[size_t(chosen)].seen) return false;
    out = t[size_t(chosen)].box;
    return true;
}

bool scrollBy(Rml::Element& box, float px) {
    if (box.GetScrollHeight() <= box.GetClientHeight()) return false;
    box.SetScrollTop(box.GetScrollTop() + px);
    return true;
}

void Follower::frame(Rml::Element& root, const char* rows, int chosen, const std::string& list) {
    const bool another = !here_ || list != list_, moved = another || chosen != chosen_;
    if (!moved && !again_) return;
    again_ = moved;
    const std::vector<Rml::Element*> shown = shownOf(root, rows);
    if (another && !shown.empty())
        if (Rml::Element* box = listOf(*shown.front())) box->SetScrollTop(0);
    here_ = true, list_ = list;
    chosen_ = chosen < int(shown.size()) ? chosen : -1;  // its row is not there yet: looked for again the next picture
    if (chosen_ >= 0) bringInSight(*shown[size_t(chosen_)]);
}

void Follower::gone() { here_ = false; }

void Opened::frame(Rml::Element& root, const char* selector, int row) {
    if (again_)
        for (Rml::Element* e : shownOf(root, selector)) bringInSight(*e);
    again_ = row != row_;
    row_ = row;
}

void Walk::take(Rml::Element& root, const char* selector) {
    std::vector<padnav::Target> now = targetsOf(root, selector);
    focus_ = padnav::kept(targets_, focus_, now);
    targets_ = std::move(now);
}

void Walk::show(Rml::Element& root, const char* selector) {
    if (focus_ < 0) return;
    // taken from the document this very moment: its elements are all there
    const void* what = targets_[size_t(focus_)].what;
    if (bringInSight(*static_cast<Rml::Element*>(const_cast<void*>(what)))) take(root, selector);
}

void Walk::step(Rml::Element& root, const char* selector, padnav::Dir d) {
    take(root, selector);
    focus_ = padnav::next(targets_, focus_, d);
    show(root, selector);
}

bool Walk::press(Rml::Element& root, const char* selector) {
    take(root, selector);
    const bool stood = focus_ >= 0;
    if (!stood) focus_ = padnav::first(targets_);
    show(root, selector);
    return stood;
}

void Walk::look(Rml::Element& root, const char* selector) {
    if (focus_ >= 0) take(root, selector);
}

const panel::Box* Walk::box() const {
    return focus_ >= 0 && targets_[size_t(focus_)].seen ? &targets_[size_t(focus_)].box : nullptr;
}

}  // namespace uagfx::uikit
