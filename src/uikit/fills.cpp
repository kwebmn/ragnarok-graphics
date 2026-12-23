#include "uikit/fills.hpp"

#include <charconv>
#include <cmath>
#include <cstdlib>

#include <RmlUi/Core.h>
#include <RmlUi/Core/MeshUtilities.h>

namespace uagfx::uikit {
namespace {

// as the library rounds an element's corners (Rml::Math::Round): halves up
int whole(float v) { return int(std::floor(v + 0.5f)); }

class ElementFills final : public Rml::Element {
public:
    explicit ElementFills(const Rml::String& tag) : Rml::Element(tag) {}

protected:
    void OnAttributeChange(const Rml::ElementAttributes& changed) override {
        Rml::Element::OnAttributeChange(changed);
        if (changed.count("boxes")) dirty_ = true;
    }
    void OnRender() override {
        const float opacity = GetComputedValues().opacity();
        if (dirty_ || opacity != opacity_) build(opacity);
        geometry_.Render(GetAbsoluteOffset(Rml::BoxArea::Border));
    }

private:
    void build(float opacity) {
        dirty_ = false;
        opacity_ = opacity;
        Rml::RenderManager* rm = GetRenderManager();
        if (!rm) return;
        Rml::Mesh mesh = geometry_.Release(Rml::Geometry::ReleaseMode::ClearMesh);
        for (const Rect& r : fillsOf(GetAttribute<Rml::String>("boxes", ""))) {
            const Rml::Colourb c(Rml::byte(r.rgba >> 24), Rml::byte(r.rgba >> 16), Rml::byte(r.rgba >> 8),
                                 Rml::byte(r.rgba));
            Rml::MeshUtilities::GenerateQuad(mesh, {float(r.x), float(r.y)}, {float(r.w), float(r.h)},
                                             c.ToPremultiplied(opacity));
        }
        if (mesh) geometry_ = rm->MakeGeometry(std::move(mesh));
    }
    Rml::Geometry geometry_;
    bool dirty_ = true;
    float opacity_ = -1;
};
Rml::ElementInstancerGeneric<ElementFills> g_fills;

}  // namespace

std::string fillsText(const std::vector<Fill>& fills) {
    std::string out;
    out.reserve(fills.size() * 28);
    char b[64];
    for (const Fill& f : fills) {
        const int x = whole(f.x), y = whole(f.y), w = whole(f.x + f.w) - x, h = whole(f.y + f.h) - y;
        if (w <= 0 || h <= 0 || !(f.rgba & 0xFF)) continue;
        char* p = b;
        for (const int v : {x, y, w, h}) p = std::to_chars(p, b + sizeof b, v).ptr, *p++ = ' ';
        p = std::to_chars(p, b + sizeof b, f.rgba, 16).ptr;
        *p++ = ';';
        out.append(b, p);
    }
    return out;
}

std::vector<Rect> fillsOf(std::string_view text) {
    std::vector<Rect> out;
    const char *p = text.data(), *end = p + text.size();
    const auto next = [&](auto& v, int base, char after) {
        const auto r = std::from_chars(p, end, v, base);
        if (r.ec != std::errc{} || r.ptr == end || *r.ptr != after) return false;
        p = r.ptr + 1;
        return true;
    };
    for (Rect r; p < end;) {
        if (!next(r.x, 10, ' ') || !next(r.y, 10, ' ') || !next(r.w, 10, ' ') || !next(r.h, 10, ' ') ||
            !next(r.rgba, 16, ';'))
            break;
        out.push_back(r);
    }
    return out;
}

void registerFills() { Rml::Factory::RegisterElementInstancer("ua-fills", &g_fills); }

}  // namespace uagfx::uikit
