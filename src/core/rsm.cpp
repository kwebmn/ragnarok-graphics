#include "core/rsm.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <utility>

namespace uagfx::rsm {
namespace {

class Reader {
public:
    Reader(const uint8_t* d, size_t n) : d_(d), n_(n) {}
    bool skip(size_t k) {
        if (n_ - p_ < k) return ok_ = false;
        p_ += k;
        return true;
    }
    template <typename T>
    T get() {
        T v{};
        if (n_ - p_ < sizeof v) {
            ok_ = false;
            return v;
        }
        std::memcpy(&v, d_ + p_, sizeof v);
        p_ += sizeof v;
        return v;
    }
    std::string name(size_t width) {
        if (n_ - p_ < width) {
            ok_ = false;
            return {};
        }
        const char* s = reinterpret_cast<const char*>(d_ + p_);
        p_ += width;
        return std::string(s, strnlen(s, width));
    }
    bool ok() const { return ok_; }

private:
    const uint8_t* d_;
    size_t n_;
    size_t p_ = 0;
    bool ok_ = true;
};

struct Node {
    std::string name, parent;
    std::vector<int32_t> textures;  // the model's texture of each of the node's
    float mat[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    float offset[3] = {0, 0, 0}, pos[3] = {0, 0, 0};
    float angle = 0, axis[3] = {0, 1, 0}, scale[3] = {1, 1, 1};
    std::vector<float> verts;   // x y z
    std::vector<float> tverts;  // 3.0.4-beta.14: u v
    struct Face {
        uint16_t v[3];
        uint16_t tv[3];  // 3.0.4-beta.14
        uint16_t texture;
        bool twoSided;
        int32_t group;  // 3.0.29-beta.67: smoothed with its node's others of it
    };
    std::vector<Face> faces;
};

// A node's faces' ways out of it, three corners each (x y z), in its own frame (Face::out)
std::vector<float> outwards(const Node& n, bool smooth) {
    std::vector<float> out(n.faces.size() * 9, 0.0f);
    const auto unit = [](float p[3]) {
        const float l = std::sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
        for (int a = 0; a < 3 && l > 0.0f; ++a) p[a] /= l;
    };
    std::map<std::pair<uint16_t, int32_t>, std::array<float, 3>> sums;  // a vertex's in a smoothing group
    for (size_t k = 0; k < n.faces.size(); ++k) {
        const Node::Face& f = n.faces[k];
        bool whole = true;
        for (const uint16_t v : f.v) whole = whole && size_t(v) * 3 + 2 < n.verts.size();
        if (!whole) continue;
        const float *a = &n.verts[size_t(f.v[0]) * 3], *b = &n.verts[size_t(f.v[1]) * 3],
                    *c = &n.verts[size_t(f.v[2]) * 3];
        const float ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2];
        const float vx = c[0] - a[0], vy = c[1] - a[1], vz = c[2] - a[2];
        float way[3] = {uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx};
        unit(way);
        for (int corner = 0; corner < 3; ++corner) std::copy(way, way + 3, &out[k * 9 + size_t(corner) * 3]);
        for (int corner = 0; smooth && corner < 3; ++corner) {  // once a vertex
            if ((corner > 0 && f.v[corner] == f.v[0]) || (corner > 1 && f.v[corner] == f.v[1])) continue;
            std::array<float, 3>& sum = sums[{f.v[corner], f.group}];
            for (size_t i = 0; i < 3; ++i) sum[i] += way[i];
        }
    }
    for (auto& s : sums) unit(s.second.data());
    for (size_t k = 0; smooth && k < n.faces.size(); ++k)
        for (size_t corner = 0; corner < 3; ++corner) {
            const auto s = sums.find({n.faces[k].v[corner], n.faces[k].group});
            if (s != sums.end()) std::copy(s->second.begin(), s->second.end(), &out[k * 9 + corner * 3]);
        }
    return out;
}

void turn(const float axis[3], float angle, float p[3]) {
    float x = axis[0], y = axis[1], z = axis[2];
    const float l = std::sqrt(x * x + y * y + z * z);
    if (l < 1e-9f || angle == 0.0f) return;
    x /= l, y /= l, z /= l;
    const float c = std::cos(angle), s = std::sin(angle), d = x * p[0] + y * p[1] + z * p[2];
    const float cx[3] = {y * p[2] - z * p[1], z * p[0] - x * p[2], x * p[1] - y * p[0]};
    const float a[3] = {x, y, z};
    for (int k = 0; k < 3; ++k) p[k] = p[k] * c + a[k] * d * (1.0f - c) + cx[k] * s;
}

}  // namespace

bool parse(const uint8_t* data, size_t size, Model& out, std::string& error) {
    out = Model{};
    if (!data || size < 6 || std::memcmp(data, "GRSM", 4) != 0) {
        error = "not a model file (GRSM)";
        return false;
    }
    Reader r(data, size);
    r.skip(4);
    const int major = r.get<uint8_t>(), minor = r.get<uint8_t>();
    const int v = major * 256 + minor;
    out.version = v;
    if (v >= 0x200) {
        error = "a model file of version 2 (not read)";
        return false;
    }
    r.skip(4);  // the animation's length
    const int32_t shading = r.get<int32_t>();  // 0 none, 1 a face by itself, 2 smooth
    out.lit = shading != 0;
    if (v >= 0x104) r.skip(1);  // alpha
    r.skip(16);
    const int32_t textureCount = r.get<int32_t>();
    if (!r.ok() || textureCount < 0 || textureCount > 4096) {
        error = "a damaged model file";
        return false;
    }
    std::vector<std::string> textures;
    for (int32_t i = 0; i < textureCount; ++i) textures.push_back(r.name(40));
    const std::string mainName = r.name(40);
    const int32_t nodeCount = r.get<int32_t>();
    if (!r.ok() || nodeCount < 1 || nodeCount > 4096) {
        error = "a damaged model file";
        return false;
    }
    std::vector<Node> nodes(static_cast<size_t>(nodeCount));
    for (Node& n : nodes) {
        n.name = r.name(40);
        n.parent = r.name(40);
        const int32_t tc = r.get<int32_t>();
        if (!r.ok() || tc < 0 || tc > 4096) {
            error = "a damaged model file";
            return false;
        }
        for (int32_t i = 0; i < tc; ++i) n.textures.push_back(r.get<int32_t>());
        for (float& f : n.mat) f = r.get<float>();
        for (float& f : n.offset) f = r.get<float>();
        for (float& f : n.pos) f = r.get<float>();
        n.angle = r.get<float>();
        for (float& f : n.axis) f = r.get<float>();
        for (float& f : n.scale) f = r.get<float>();
        const int32_t vc = r.get<int32_t>();
        if (!r.ok() || vc < 0 || vc > 1000000) {
            error = "a damaged model file";
            return false;
        }
        n.verts.resize(size_t(vc) * 3);
        for (float& f : n.verts) f = r.get<float>();
        const int32_t tvc = r.get<int32_t>();
        if (!r.ok() || tvc < 0 || tvc > 1000000) {
            error = "a damaged model file";
            return false;
        }
        n.tverts.resize(size_t(tvc) * 2);
        for (int32_t i = 0; i < tvc; ++i) {  // 3.0.4-beta.14: kept (1.2 and later a colour first)
            if (v >= 0x102) r.skip(4);
            n.tverts[size_t(i) * 2] = r.get<float>();
            n.tverts[size_t(i) * 2 + 1] = r.get<float>();
        }
        const int32_t fc = r.get<int32_t>();
        if (!r.ok() || fc < 0 || fc > 1000000) {
            error = "a damaged model file";
            return false;
        }
        for (int32_t i = 0; i < fc; ++i) {
            Node::Face f{};
            for (uint16_t& x : f.v) x = r.get<uint16_t>();
            for (uint16_t& x : f.tv) x = r.get<uint16_t>();  // its texture coordinates
            f.texture = r.get<uint16_t>();
            r.skip(2);  // padding
            f.twoSided = r.get<int32_t>() != 0;
            f.group = v >= 0x102 ? r.get<int32_t>() : 0;
            n.faces.push_back(f);
        }
        if (v >= 0x105) {
            const int32_t keys = r.get<int32_t>();
            if (keys < 0 || keys > 100000) break;
            r.skip(size_t(keys) * 16);
        }
        const int32_t keys = r.get<int32_t>();
        if (!r.ok() || keys < 0 || keys > 100000) break;
        r.skip(size_t(keys) * 20);
    }
    if (!r.ok() && nodes.front().faces.empty()) {
        error = "a model file cut short";
        return false;
    }
    // each node's vertices into the model: its matrix and offset (not the main node's offset), then up the chain its
    // scale, turn and place (not the main node's place)
    const auto find = [&](const std::string& name) -> const Node* {
        for (const Node& n : nodes)
            if (n.name == name) return &n;
        return nullptr;
    };
    // a point of a node's in the model (a way: turned alone)
    const auto intoModel = [&](const Node& n, float p[3], bool way) {
        const bool main = n.name == mainName && n.parent.empty();
        const float *m = n.mat, x = p[0], y = p[1], z = p[2];
        for (int a = 0; a < 3; ++a) p[a] = m[a] * x + m[3 + a] * y + m[6 + a] * z;
        if (!main && !way)
            for (int a = 0; a < 3; ++a) p[a] += n.offset[a];
        const Node* cur = &n;
        for (int depth = 0; cur && depth < 64; ++depth) {
            for (int a = 0; a < 3; ++a) p[a] *= cur->scale[a];
            turn(cur->axis, cur->angle, p);
            const bool curMain = cur->name == mainName && cur->parent.empty();
            if (!curMain && !way)
                for (int a = 0; a < 3; ++a) p[a] += cur->pos[a];
            const Node* up = cur->parent.empty() ? nullptr : find(cur->parent);
            cur = up == cur ? nullptr : up;
        }
    };
    std::vector<std::vector<float>> placed(nodes.size());
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    for (size_t i = 0; i < nodes.size(); ++i) {
        const Node& n = nodes[i];
        placed[i].resize(n.verts.size());
        for (size_t k = 0; k + 2 < n.verts.size(); k += 3) {
            float p[3] = {n.verts[k], n.verts[k + 1], n.verts[k + 2]};
            intoModel(n, p, false);
            for (int a = 0; a < 3; ++a) {
                placed[i][k + size_t(a)] = p[a];
                lo[a] = std::min(lo[a], p[a]);
                hi[a] = std::max(hi[a], p[a]);
            }
        }
    }
    if (lo[0] > hi[0]) {
        error = "a model with no vertices";
        return false;
    }
    // as the game stands it: the middle across over the place, the bottom (the largest y) on the ground
    const float shift[3] = {-(lo[0] + hi[0]) * 0.5f, -hi[1], -(lo[2] + hi[2]) * 0.5f};
    for (int a = 0; a < 3; ++a) {
        out.lo[a] = lo[a] + shift[a];
        out.hi[a] = hi[a] + shift[a];
    }
    out.textures = textures;  // 3.0.4-beta.14: the faces whole
    for (size_t i = 0; i < nodes.size(); ++i) {
        const Node& n = nodes[i];
        const std::vector<float> ways = outwards(n, shading == 2);
        for (size_t at = 0; at < n.faces.size(); ++at) {
            const Node::Face& f = n.faces[at];
            if (f.texture >= n.textures.size()) continue;
            const int32_t t = n.textures[f.texture];
            if (t < 0 || size_t(t) >= textures.size()) continue;
            Face face;
            face.texture = int(t);
            face.twoSided = f.twoSided;
            std::memcpy(face.out, ways.data() + at * 9, sizeof face.out);
            for (float(&way)[3] : face.out) intoModel(n, way, true);
            bool whole = true;
            for (int k = 0; k < 3; ++k) {
                if (size_t(f.v[k]) * 3 + 2 >= placed[i].size()) whole = false;
                if (!whole) break;
                for (int a = 0; a < 3; ++a) face.pos[k][a] = placed[i][size_t(f.v[k]) * 3 + size_t(a)] + shift[a];
                if (size_t(f.tv[k]) * 2 + 1 < n.tverts.size()) {
                    face.uv[k][0] = n.tverts[size_t(f.tv[k]) * 2];
                    face.uv[k][1] = n.tverts[size_t(f.tv[k]) * 2 + 1];
                }
            }
            if (whole) out.faces.push_back(face);
        }
    }
    for (size_t i = 0; i < nodes.size(); ++i) {
        const Node& n = nodes[i];
        for (const Node::Face& f : n.faces) {
            if (f.texture >= n.textures.size()) continue;
            const int32_t t = n.textures[f.texture];
            if (t < 0 || size_t(t) >= textures.size()) continue;
            Part* part = nullptr;
            for (Part& p : out.parts)
                if (p.texture == textures[size_t(t)]) part = &p;
            if (!part) {
                out.parts.push_back(Part{});
                part = &out.parts.back();
                part->texture = textures[size_t(t)];
                for (int a = 0; a < 3; ++a) {
                    part->lo[a] = 1e30f;
                    part->hi[a] = -1e30f;
                }
            }
            ++part->faces;
            for (uint16_t vi : f.v) {
                if (size_t(vi) * 3 + 2 >= placed[i].size()) continue;
                for (int a = 0; a < 3; ++a) {
                    const float c = placed[i][size_t(vi) * 3 + size_t(a)] + shift[a];
                    part->lo[a] = std::min(part->lo[a], c);
                    part->hi[a] = std::max(part->hi[a], c);
                }
            }
        }
    }
    return true;
}

}  // namespace uagfx::rsm
