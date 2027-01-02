#include "uikit/triangles.hpp"

#include <RmlUi/Core.h>

#include <cstring>
#include <utility>

namespace uagfx::uikit {
namespace {

bool same(const uaui::Triangles& a, const uaui::Triangles& b) {
    static_assert(sizeof(uaui::Point) == 5 * 4, "no gap between its fields: compared as bytes");
    return a.points.size() == b.points.size() && a.indices == b.indices &&
           (a.points.empty() || !std::memcmp(a.points.data(), b.points.data(), a.points.size() * sizeof(uaui::Point)));
}

class ElementMesh final : public Rml::Element {
public:
    explicit ElementMesh(const Rml::String& tag) : Rml::Element(tag) {}

    void show(const std::string& source, uaui::Triangles& mesh) {
        if (source != source_) {
            source_ = source;
            texture_ = {};
            MarkChanged();
        }
        if (same(mesh_, mesh)) return;
        std::swap(mesh_, mesh);
        dirty_ = true;
        MarkChanged();
    }

protected:
    void OnRender() override {
        Rml::RenderManager* rm = GetRenderManager();
        if (!rm || mesh_.indices.empty()) return;
        if (!texture_ && !source_.empty()) texture_ = rm->LoadTexture(source_);
        const float opacity = GetComputedValues().opacity();
        if (dirty_ || opacity != opacity_) {
            dirty_ = false, opacity_ = opacity;
            geometryOf(geometry_, *rm, mesh_, opacity);
        }
        if (geometry_) geometry_.Render(GetAbsoluteOffset(Rml::BoxArea::Border).Round(), texture_);
    }

private:
    std::string source_;
    Rml::Texture texture_;
    uaui::Triangles mesh_;
    Rml::Geometry geometry_;
    bool dirty_ = false;
    float opacity_ = -1;
};
Rml::ElementInstancerGeneric<ElementMesh> g_mesh;

}  // namespace

void geometryOf(Rml::Geometry& to, Rml::RenderManager& rm, const uaui::Triangles& mesh, float opacity) {
    Rml::Mesh out = to.Release(Rml::Geometry::ReleaseMode::ClearMesh);
    const auto part = [&](uint32_t c, int shift) { return Rml::byte(float((c >> shift) & 0xFF) * opacity + 0.5f); };
    out.vertices.reserve(mesh.points.size());
    for (const uaui::Point& p : mesh.points) {
        Rml::Vertex v;
        v.position = {p.x, p.y};
        v.colour = Rml::ColourbPremultiplied(part(p.argb, 16), part(p.argb, 8), part(p.argb, 0), part(p.argb, 24));
        v.tex_coord = {p.u, p.v};
        out.vertices.push_back(v);
    }
    out.indices.assign(mesh.indices.begin(), mesh.indices.end());
    if (out) to = rm.MakeGeometry(std::move(out));
}

void showTriangles(Rml::Element* element, const std::string& source, uaui::Triangles& mesh) {
    if (element && element->GetTagName() == "ua-mesh") static_cast<ElementMesh*>(element)->show(source, mesh);
}

void registerTriangles() { Rml::Factory::RegisterElementInstancer("ua-mesh", &g_mesh); }

}  // namespace uagfx::uikit
