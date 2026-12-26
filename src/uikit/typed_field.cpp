#include "uikit/typed_field.hpp"

#include <algorithm>
#include <utility>

#include <RmlUi/Core.h>
#include <RmlUi/Core/ElementText.h>
#include <RmlUi/Core/MeshUtilities.h>

namespace uagfx::uikit {
namespace {

class ElementTypedField final : public Rml::Element {
public:
    explicit ElementTypedField(const Rml::String& tag) : Rml::Element(tag) {}

protected:
    void OnAttributeChange(const Rml::ElementAttributes& changed) override {
        Rml::Element::OnAttributeChange(changed);
        moved_ = moved_ || changed.count("caret") || changed.count("anchor");
    }
    void OnLayout() override {
        Rml::Element::OnLayout();
        caret_ = shownCaret();
        if (caret_) end_ = caret_->GetRelativeOffset(Rml::BoxArea::Border);  // where the layout put it
        place();
    }
    void OnUpdate() override {
        Rml::Element::OnUpdate();
        SetClass("typed", shownCaret() != nullptr);
        if (moved_ && caret_ == shownCaret()) place();  // another one shown now: the layout comes, and places it
    }
    void OnRender() override {
        Rml::Element::OnRender();
        // the element's own drawing is not cut by its box, only its children's: cut here
        const float left = GetScrollLeft(), from = std::max(from_, left + GetClientLeft()),
                    to = std::min(to_, left + GetClientLeft() + GetClientWidth());
        if (to <= from) return;
        const auto& v = GetComputedValues();
        const float box = GetBox().GetSize(Rml::BoxArea::Content).y, high = std::min(box, 1.45f * v.font_size());
        const Drawn now{from - left, to - from, GetBox().GetPosition(Rml::BoxArea::Content).y + (box - high) / 2, high,
                        v.image_color().ToPremultiplied(v.opacity())};
        Rml::RenderManager* rm = GetRenderManager();
        if (!rm) return;
        if (!(now == drawn_)) {
            drawn_ = now;
            Rml::Mesh mesh = ground_.Release(Rml::Geometry::ReleaseMode::ClearMesh);
            Rml::MeshUtilities::GenerateQuad(mesh, {now.x, now.y}, {now.w, now.h}, now.colour);
            ground_ = rm->MakeGeometry(std::move(mesh));
        }
        ground_.Render(GetAbsoluteOffset(Rml::BoxArea::Border));
    }

private:
    struct Drawn {
        float x = 0, w = 0, y = 0, h = 0;
        Rml::ColourbPremultiplied colour;
        bool operator==(const Drawn& o) const {
            return x == o.x && w == o.w && y == o.y && h == o.h && colour == o.colour;
        }
    };
    Rml::Element* shownCaret() const {
        for (int i = 0; i < GetNumChildren(); ++i) {
            Rml::Element* c = GetChild(i);
            if (!c->IsClassSet("caret") && !c->IsClassSet("gwcaret")) continue;
            const Rml::Property* display = c->GetProperty(Rml::PropertyId::Display);  // known before the styles are
            if (!display || display->Get<Rml::Style::Display>() != Rml::Style::Display::None) return c;
        }
        return nullptr;
    }
    void place() {
        moved_ = false;
        from_ = to_ = 0;
        if (!caret_) return SetScrollLeft(0);
        auto* w = rmlui_dynamic_cast<Rml::ElementText*>(caret_->GetPreviousSibling());  // the words it stands in
        const Rml::String text = w ? w->GetText() : Rml::String();
        const int end = int(text.size());
        const auto spot = [&](const char* name, int none) {
            int v = GetAttribute<int>(name, -1);
            v = v < 0 ? none : std::min(v, end);  // the words may be shorter already than when it was told
            while (v > 0 && v < end && (static_cast<unsigned char>(text[size_t(v)]) & 0xC0) == 0x80) --v;  // a letter's
            return v;
        };
        const auto wide = [&](int n) {
            return n > 0 ? float(Rml::ElementUtilities::GetStringWidth(w, text.substr(0, size_t(n)))) : 0.0f;
        };
        const int at = spot("caret", end), anchor = spot("anchor", at);
        const Rml::Box& c = caret_->GetBox();
        const auto margin = [&](Rml::BoxEdge side) { return c.GetEdge(Rml::BoxArea::Margin, side); };
        // from the words' beginning, as their letters are drawn - the layout sums its words, each to a whole pixel
        const float start = w ? w->GetRelativeOffset(Rml::BoxArea::Content).x : end_.x - margin(Rml::BoxEdge::Left);
        const float x = start + wide(at);
        // 3.0.27-beta.85: before a letter - between it and the last one, not over it (a thin «l» was gone under it)
        const float off = at < end ? -c.GetSize(Rml::BoxArea::Border).x / 2 : margin(Rml::BoxEdge::Left);
        caret_->SetOffset({x + off, end_.y}, caret_->GetOffsetParent());
        if (anchor != at) from_ = start + wide(std::min(at, anchor)), to_ = start + wide(std::max(at, anchor));
        // scrolled as far as it is needed to see the caret, with its room at either side
        const float in = x - GetClientLeft(), before = GetBox().GetEdge(Rml::BoxArea::Padding, Rml::BoxEdge::Left),
                    after = c.GetSize(Rml::BoxArea::Margin).x;
        SetScrollLeft(std::min(std::max(GetScrollLeft(), in + after - GetClientWidth()), in - before));
    }

    Rml::Element* caret_ = nullptr;  // the one shown at the last layout
    Rml::Vector2f end_;
    bool moved_ = false;
    float from_ = 0, to_ = 0;  // what is chosen, from the field's left border
    Rml::Geometry ground_;
    Drawn drawn_;
};
Rml::ElementInstancerGeneric<ElementTypedField> g_typedField;

}  // namespace

void registerTypedField() { Rml::Factory::RegisterElementInstancer("ua-field", &g_typedField); }

}  // namespace uagfx::uikit
