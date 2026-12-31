#include "uikit/map_square.hpp"

#include <RmlUi/Core.h>

#include "core/minimap_draw.hpp"

namespace uagfx::uikit {
namespace {

class ElementMap final : public Rml::Element {
public:
    explicit ElementMap(const Rml::String& tag) : Rml::Element(tag) {}

    void show(const std::string& source, const minimap::Drawn& drawn) {
        if (source != source_) {
            source_ = source;
            texture_ = {};
            MarkChanged();
        }
        take(still_, drawn.still, drawn.made);
        take(turning_, drawn.turning, drawn.turned);
    }

protected:
    void OnRender() override {
        Rml::RenderManager* rm = GetRenderManager();
        if (!rm || !still_.made) return;  // nothing given yet
        if (!texture_) texture_ = rm->LoadTexture(source_);
        const float opacity = GetComputedValues().opacity();
        const Rml::Vector2f at = GetAbsoluteOffset(Rml::BoxArea::Border).Round();  // its pixels on the screen's
        for (Layer* l : {&still_, &turning_}) {
            if (l->dirty || l->opacity != opacity) build(*l, *rm, opacity);
            if (l->geometry) l->geometry.Render(at, texture_);
        }
    }

private:
    struct Layer {
        minimap::Mesh mesh;
        unsigned made = 0;  // which one of the drawing's
        Rml::Geometry geometry;
        bool dirty = false;
        float opacity = -1;
    };
    void take(Layer& l, const minimap::Mesh& mesh, unsigned made) {
        if (l.made == made) return;
        l.mesh = mesh;
        l.made = made;
        l.dirty = true;
        MarkChanged();
    }
    static void build(Layer& l, Rml::RenderManager& rm, float opacity) {
        l.dirty = false;
        l.opacity = opacity;
        Rml::Mesh mesh = l.geometry.Release(Rml::Geometry::ReleaseMode::ClearMesh);
        const auto part = [&](uint32_t c, int shift) {
            return Rml::byte(float((c >> shift) & 0xFF) * opacity + 0.5f);
        };
        mesh.vertices.reserve(l.mesh.points.size());
        for (const uaui::Point& p : l.mesh.points) {
            Rml::Vertex v;
            v.position = {p.x, p.y};
            v.colour = Rml::ColourbPremultiplied(part(p.argb, 16), part(p.argb, 8), part(p.argb, 0), part(p.argb, 24));
            v.tex_coord = {p.u, p.v};
            mesh.vertices.push_back(v);
        }
        mesh.indices.assign(l.mesh.indices.begin(), l.mesh.indices.end());
        if (mesh) l.geometry = rm.MakeGeometry(std::move(mesh));
    }

    std::string source_;
    Rml::Texture texture_;
    Layer still_, turning_;
};
Rml::ElementInstancerGeneric<ElementMap> g_map;

}  // namespace

void showMap(Rml::Element* map, const std::string& source, const minimap::Drawn& drawn) {
    if (map && map->GetTagName() == "ua-map") static_cast<ElementMap*>(map)->show(source, drawn);
}

void registerMap() { Rml::Factory::RegisterElementInstancer("ua-map", &g_map); }

}  // namespace uagfx::uikit
