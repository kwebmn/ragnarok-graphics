#include "core/own_models.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

namespace uagfx::own_models {
namespace {

std::string lower(std::string s) {  // the ASCII letters (the Korean names' cp949 bytes stay)
    for (char& c : s) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
    return s;
}

constexpr uint32_t kNone = 0xFFFFFFFFu;
constexpr size_t kMostOfBatch = 65535;  // a batch of 16-bit indices: its vertices at the most

// The placing of a map's models (3.0.29-beta.46; three std::maps a corner before: a town's and its neighbours' 6000
// models took the maps' reader 455 of its 2200 ms): the instances by their chunks, each chunk's corners by themselves
// on a bench used again for the next - by any helper
struct File {
    const rsm::Model* its = nullptr;
    std::vector<int> textures;  // the mesh's index of each of its own; -1: no face names it
    size_t faces = 0;           // that name one
};
struct Placed {  // an instance to be placed
    const rsw::Model* at;
    const File* file;
};
struct Square {  // a chunk's: its instances, from..to of the list
    int x = 0, y = 0;
    size_t from = 0, to = 0, corners = 0;
};

class Bench {
public:
    void place(const Square& q, const std::vector<Placed>& list, size_t textures, terrain::Mesh& m,
               std::vector<uint8_t>* sides) {
        start(q.corners, textures);
        for (size_t i = q.from; i < q.to; ++i) triangles(list[i]);
        lay(q, m, sides);
        for (const int t : used_) partOf_[size_t(t)] = -1;
    }

private:
    struct Triangle {
        uint32_t v[3];
        uint32_t part;
        uint8_t side;
    };
    void start(size_t corners, size_t textures) {
        shift_ = 58;
        while (shift_ > 34 && size_t(1) << (64 - shift_) < corners * 2) --shift_;
        table_.assign(size_t(1) << (64 - shift_), kNone);
        partOf_.resize(std::max(partOf_.size(), textures), -1);
        vertices_.clear(), vertexPart_.clear(), triangles_.clear(), used_.clear(), partSize_.clear();
    }
    void triangles(const Placed& one) {
        const rsw::Model& at = *one.at;
        const rsw::Placing placing(at);
        const Side front = at.scale[0] * at.scale[1] * at.scale[2] < 0.0f ? kFrontMirrored : kFront;
        for (const rsm::Face& f : one.file->its->faces) {
            if (f.texture < 0 || size_t(f.texture) >= one.file->textures.size()) continue;
            float p[3][3];
            for (int k = 0; k < 3; ++k) {
                std::copy(f.pos[k], f.pos[k] + 3, p[k]);
                placing.put(p[k]);
            }
            const float ax = p[1][0] - p[0][0], ay = p[1][1] - p[0][1], az = p[1][2] - p[0][2];
            const float bx = p[2][0] - p[0][0], by = p[2][1] - p[0][1], bz = p[2][2] - p[0][2];
            float n[3] = {ay * bz - az * by, az * bx - ax * bz, ax * by - ay * bx};
            const float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (l < 1e-9f) continue;  // no area
            for (float& c : n) c /= l;
            const int texture = one.file->textures[size_t(f.texture)];
            int& part = partOf_[size_t(texture)];
            if (part < 0) part = int(used_.size()), used_.push_back(texture), partSize_.push_back(0);
            Triangle t;
            t.part = uint32_t(part);
            t.side = f.twoSided ? kBothSides : front;
            for (int k = 0; k < 3; ++k) {
                t.v[k] = vertexOf(p[k], f.uv[k], t.part);
                terrain::Vertex& v = vertices_[t.v[k]];
                for (int a = 0; a < 3; ++a) v.normal[a] += n[a];  // made unit once all its faces are in
            }
            ++partSize_[t.part];
            triangles_.push_back(t);
        }
    }
    // a corner's vertex in its texture's part: one for all of the same place and texture coordinates, by their bits
    uint32_t vertexOf(const float p[3], const float uv[2], uint32_t part) {
        uint32_t k[5];
        std::memcpy(k, p, 12);
        std::memcpy(k + 3, uv, 8);
        uint64_t h = part;
        for (const uint32_t b : k) h = (h ^ b) * 0x9E3779B97F4A7C15ull, h ^= h >> 32;
        for (size_t at = size_t(h * 0x9E3779B97F4A7C15ull >> shift_);; at = (at + 1) & (table_.size() - 1)) {
            uint32_t& there = table_[at];
            if (there == kNone) {
                terrain::Vertex v{};
                std::copy(p, p + 3, v.pos);
                v.plain = v.pos[1];  // 3.0.4-beta.29: the ground's own (not eased)
                v.uv[0] = uv[0], v.uv[1] = uv[1];
                v.color = 0xFFFFFFFFu;
                there = uint32_t(vertices_.size());
                vertices_.push_back(v), vertexPart_.push_back(part);
                return there;
            }
            const terrain::Vertex& v = vertices_[there];
            if (vertexPart_[there] == part && !std::memcmp(v.pos, k, 12) && !std::memcmp(v.uv, k + 3, 8)) return there;
        }
    }
    // its parts by their textures, each a batch - past kMostOfBatch vertices it goes on in another (its triangles'
    // corners taken again there)
    void lay(const Square& q, terrain::Mesh& m, std::vector<uint8_t>* sides) {
        if (triangles_.empty()) return;
        std::vector<uint32_t> order(used_.size()), first(used_.size() + 1, 0), next(used_.size());
        for (uint32_t k = 0; k < order.size(); ++k) order[k] = k;
        std::sort(order.begin(), order.end(), [this](uint32_t a, uint32_t b) { return used_[a] < used_[b]; });
        for (size_t k = 0; k < order.size(); ++k)
            next[order[k]] = first[k], first[k + 1] = first[k] + partSize_[order[k]];
        byPart_.resize(triangles_.size());
        for (uint32_t t = 0; t < triangles_.size(); ++t) byPart_[next[triangles_[t].part]++] = t;
        local_.assign(vertices_.size(), kNone);
        terrain::Chunk ch;
        ch.cellX = q.x * terrain::kChunk, ch.cellY = q.y * terrain::kChunk;
        ch.firstVertex = uint32_t(m.vertices.size()), ch.firstBatch = uint32_t(m.batches.size());
        for (int k = 0; k < 3; ++k) ch.lo[k] = 1e30f, ch.hi[k] = -1e30f;
        for (size_t k = 0; k < order.size(); ++k)
            for (uint32_t i = first[k]; i < first[k + 1];) {
                terrain::Batch batch;
                batch.texture = used_[order[k]];
                batch.firstVertex = uint32_t(m.vertices.size()), batch.firstIndex = uint32_t(m.indices.size());
                for (; i < first[k + 1] && batch.vertexCount + 3 <= kMostOfBatch; ++i) {
                    const Triangle& t = triangles_[byPart_[i]];
                    if (sides) sides->push_back(t.side);
                    for (const uint32_t pv : t.v) {
                        if (local_[pv] == kNone) local_[pv] = batch.vertexCount++, give(vertices_[pv], ch, m);
                        m.indices.push_back(local_[pv]);
                    }
                }
                batch.indexCount = uint32_t(m.indices.size()) - batch.firstIndex;
                m.batches.push_back(batch);
                if (i < first[k + 1]) local_.assign(vertices_.size(), kNone);
            }
        ch.vertexCount = uint32_t(m.vertices.size()) - ch.firstVertex;
        ch.batchCount = uint32_t(m.batches.size()) - ch.firstBatch;
        m.chunks.push_back(ch);
    }
    static void give(terrain::Vertex v, terrain::Chunk& ch, terrain::Mesh& m) {
        const float l =
            std::sqrt(v.normal[0] * v.normal[0] + v.normal[1] * v.normal[1] + v.normal[2] * v.normal[2]);
        for (float& c : v.normal) c = l > 1e-9f ? c / l : 0.0f;
        for (int a = 0; a < 3; ++a) ch.lo[a] = std::min(ch.lo[a], v.pos[a]), ch.hi[a] = std::max(ch.hi[a], v.pos[a]);
        m.vertices.push_back(v);
    }
    int shift_ = 58;               // 64 less the table's power of two
    std::vector<uint32_t> table_;  // the corners' vertices
    std::vector<terrain::Vertex> vertices_;
    std::vector<uint32_t> vertexPart_, partSize_, byPart_, local_;
    std::vector<Triangle> triangles_;
    std::vector<int> used_, partOf_;  // the parts' textures; a texture's part (-1 none)
};

}  // namespace

terrain::Mesh place(const std::vector<rsw::Model>& instances, const std::vector<const rsm::Model*>& files, int width,
                    int height, float zoom, std::vector<std::string>& textures, std::vector<uint8_t>* sides,
                    const parallel::For& run) {
    std::unordered_map<std::string, int> known;  // a texture's name (lower case) -> its index
    std::unordered_map<const rsm::Model*, File> theirs;
    std::vector<Placed> list;
    std::vector<int64_t> squareOf;  // each's chunk's square (y, x)
    for (size_t i = 0; i < instances.size() && i < files.size(); ++i) {
        if (!files[i]) continue;
        File& file = theirs[files[i]];
        if (!file.its) {  // its textures named in its faces' order
            file.its = files[i];
            file.textures.assign(files[i]->textures.size(), -1);
            for (const rsm::Face& f : files[i]->faces) {
                if (f.texture < 0 || size_t(f.texture) >= file.textures.size()) continue;
                ++file.faces;
                int& at = file.textures[size_t(f.texture)];
                if (at >= 0) continue;
                const std::string& name = files[i]->textures[size_t(f.texture)];
                const auto t = known.emplace(lower(name), int(textures.size()));
                if (t.second) textures.push_back(name);
                at = t.first->second;
            }
        }
        const rsw::Model& at = instances[i];
        const int cx = std::clamp(int(std::floor(at.pos[0] / zoom + float(width) / 2.0f)), 0, std::max(width - 1, 0));
        const int cy = std::clamp(int(std::floor(at.pos[2] / zoom + float(height) / 2.0f)), 0, std::max(height - 1, 0));
        list.push_back({&at, &file});
        squareOf.push_back(int64_t(cy / terrain::kChunk) << 32 | int64_t(cx / terrain::kChunk));
    }
    std::vector<uint32_t> order(list.size());
    for (uint32_t k = 0; k < order.size(); ++k) order[k] = k;
    std::stable_sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) { return squareOf[a] < squareOf[b]; });
    std::vector<Placed> sorted;
    sorted.reserve(list.size());
    std::vector<Square> squares;
    for (const uint32_t k : order) {
        const int x = int(squareOf[k] & 0xFFFFFFFF), y = int(squareOf[k] >> 32);
        if (squares.empty() || squares.back().x != x || squares.back().y != y)
            squares.push_back({x, y, sorted.size(), sorted.size(), 0});
        sorted.push_back(list[k]);
        ++squares.back().to, squares.back().corners += list[k].file->faces * 3;
    }
    // so many corners at least a round's piece
    constexpr size_t kPiece = 12000;
    std::vector<size_t> pieces{0};
    size_t corners = 0;
    for (size_t k = 0; k < squares.size(); ++k)
        if ((corners += squares[k].corners) >= kPiece || k + 1 == squares.size()) pieces.push_back(k + 1), corners = 0;
    std::vector<terrain::Mesh> made(pieces.size() - 1);
    std::vector<std::vector<uint8_t>> madeSides(made.size());
    parallel::Lent<Bench> benches;
    parallel::all(run, made.size(), [&](size_t p) {
        std::unique_ptr<Bench> bench = benches.take();
        for (size_t k = pieces[p]; k < pieces[p + 1]; ++k)
            bench->place(squares[k], sorted, textures.size(), made[p], sides ? &madeSides[p] : nullptr);
        benches.giveBack(std::move(bench));
    });
    if (sides) sides->clear();
    if (made.size() == 1) {
        if (sides) *sides = std::move(madeSides[0]);
        return std::move(made[0]);
    }
    size_t vertices = 0, indices = 0, batches = 0, chunks = 0;
    for (const terrain::Mesh& of : made)
        vertices += of.vertices.size(), indices += of.indices.size(), batches += of.batches.size(),
            chunks += of.chunks.size();
    terrain::Mesh m;
    m.vertices.reserve(vertices), m.indices.reserve(indices), m.batches.reserve(batches), m.chunks.reserve(chunks);
    if (sides) sides->reserve(indices / 3);
    for (size_t p = 0; p < made.size(); ++p) {
        terrain::Mesh& of = made[p];
        const uint32_t vertex = uint32_t(m.vertices.size()), index = uint32_t(m.indices.size());
        const uint32_t batch = uint32_t(m.batches.size());
        m.vertices.insert(m.vertices.end(), of.vertices.begin(), of.vertices.end());
        m.indices.insert(m.indices.end(), of.indices.begin(), of.indices.end());  // each its batch's own
        for (terrain::Batch b : of.batches) b.firstVertex += vertex, b.firstIndex += index, m.batches.push_back(b);
        for (terrain::Chunk c : of.chunks) c.firstVertex += vertex, c.firstBatch += batch, m.chunks.push_back(c);
        if (sides) sides->insert(sides->end(), madeSides[p].begin(), madeSides[p].end());
        of = {};
    }
    return m;
}

namespace {

uint64_t keyOf(int x, int y, int z) {
    return (uint64_t(uint32_t(x) & 0x1FFFFF) << 42) | (uint64_t(uint32_t(y) & 0x1FFFFF) << 21) |
           uint64_t(uint32_t(z) & 0x1FFFFF);
}

}  // namespace

size_t Middles::placeOf(uint64_t key) const {
    size_t at = size_t(key * 0x9E3779B97F4A7C15ull >> shift_);
    while (taken_[at] != kFree && keys_[at] != key) at = (at + 1) & (keys_.size() - 1);
    return at;
}

Middles::Middles(const terrain::Mesh& models) {
    const size_t count = models.indices.size() / 3;
    while (size_t(1) << (64 - shift_) < count * 2) --shift_;
    keys_.resize(size_t(1) << (64 - shift_));
    taken_.resize(keys_.size(), kFree);
    triangles_.reserve(count);
    for (const terrain::Batch& b : models.batches)
        for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
            Triangle t;
            bool whole = true;
            for (int k = 0; k < 3; ++k) {
                t.v[k] = b.firstVertex + models.indices[i + uint32_t(k)];
                whole = whole && t.v[k] < models.vertices.size();
            }
            if (!whole) continue;
            float mid[3] = {0, 0, 0};
            for (int k = 0; k < 3; ++k)
                for (int a = 0; a < 3; ++a) mid[a] += models.vertices[t.v[k]].pos[a] / 3.0f;
            const uint64_t key = keyOf(int(std::lround(mid[0] * 4.0f)), int(std::lround(mid[1] * 4.0f)),
                                       int(std::lround(mid[2] * 4.0f)));
            const size_t place = placeOf(key);
            if (taken_[place] == kFree) keys_[place] = key, taken_[place] = uint32_t(triangles_.size());
            triangles_.push_back(t);
        }
}

const Middles::Triangle* Middles::at(int x, int y, int z) const {
    const uint32_t t = taken_[placeOf(keyOf(x, y, z))];
    return t == kFree ? nullptr : &triangles_[t];
}

void Learning::reset(const terrain::Mesh& models, const Middles& middles, const float toLight[3],
                     const float ambient[3], const float diffuse[3]) {
    mesh_ = &models;
    middles_ = &middles;
    std::copy(toLight, toLight + 3, toLight_);
    learnt_.assign(models.vertices.size(), 0u);
    std::fill(&sums_[0][0][0], &sums_[0][0][0] + sizeof sums_ / sizeof sums_[0][0][0], 0.0);
    a_[3] = 255.0f, b_[3] = 0.0f;
    for (int c = 0; c < 3; ++c)  // a colour's channels from the low byte: blue, green, red
        a_[c] = 255.0f * ambient[2 - c], b_[c] = 255.0f * diffuse[2 - c];
    side_ = 1.0f;  // the files' faces look outwards (nine maps' models measured)
    seen_ = matched_ = changes_ = fresh_ = 0;
}

bool Learning::note(const float corners[3][3], const uint32_t colours[3]) {
    if (!mesh_) return false;
    ++seen_;
    // how much it faces the light (both ways), its colours' mean: into the line's sums
    const float ax = corners[1][0] - corners[0][0], ay = corners[1][1] - corners[0][1];
    const float az = corners[1][2] - corners[0][2], bx = corners[2][0] - corners[0][0];
    const float by = corners[2][1] - corners[0][1], bz = corners[2][2] - corners[0][2];
    const float n[3] = {ay * bz - az * by, az * bx - ax * bz, ax * by - ay * bx};
    const float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (l > 1e-6f) {
        const float d = (n[0] * toLight_[0] + n[1] * toLight_[1] + n[2] * toLight_[2]) / l;
        for (int s = 0; s < 2; ++s) {
            const double x = std::max(0.0f, s == 0 ? d : -d);
            for (int c = 0; c < 4; ++c) {
                double mean = 0.0;
                for (int k = 0; k < 3; ++k) mean += double((colours[k] >> (c * 8)) & 0xFF) / 3.0;
                double* q = sums_[s][c];
                q[0] += 1.0, q[1] += x, q[2] += x * x, q[3] += mean, q[4] += x * mean;
            }
        }
    }
    // one of ours: its middle within a quarter unit (a corner of the quarter grid next to it too), each corner near one
    float mid[3] = {0, 0, 0};
    for (int k = 0; k < 3; ++k)
        for (int a = 0; a < 3; ++a) mid[a] += corners[k][a] / 3.0f;
    const int q[3] = {int(std::floor(mid[0] * 4.0f)), int(std::floor(mid[1] * 4.0f)), int(std::floor(mid[2] * 4.0f))};
    for (int k = 0; k < 8; ++k) {
        const Middles::Triangle* ours = middles_->at(q[0] + (k & 1), q[1] + ((k >> 1) & 1), q[2] + ((k >> 2) & 1));
        if (!ours) continue;
        int mine[3] = {-1, -1, -1};
        bool all = true;
        for (int c = 0; c < 3 && all; ++c) {
            float best = 0.09f;  // 0.3 units, squared
            for (int o = 0; o < 3; ++o) {
                const float* p = mesh_->vertices[ours->v[o]].pos;
                const float dx = p[0] - corners[c][0], dy = p[1] - corners[c][1], dz = p[2] - corners[c][2];
                const float d2 = dx * dx + dy * dy + dz * dz;
                if (d2 < best) best = d2, mine[c] = o;
            }
            all = mine[c] >= 0;
        }
        if (!all) continue;
        for (int c = 0; c < 3; ++c) {
            const uint32_t now = colours[c] ? colours[c] : 1u;
            uint32_t& kept = learnt_[ours->v[mine[c]]];
            changes_ += kept != now ? 1 : 0;
            fresh_ += kept == 0 ? 1 : 0;
            kept = now;
        }
        ++matched_;
        return true;
    }
    return false;
}

void Learning::fit() {
    double best = 0.0;
    bool have = false;
    for (int s = 0; s < 2; ++s) {
        double rss = 0.0, a[4], b[4];
        bool ok = true;
        for (int c = 0; c < 4; ++c) {
            const double* q = sums_[s][c];
            if (q[0] < 1.0) {
                ok = false;
                break;
            }
            const double d = q[0] * q[2] - q[1] * q[1];
            b[c] = std::fabs(d) < 1e-9 ? 0.0 : (q[0] * q[4] - q[1] * q[3]) / d;
            a[c] = (q[3] - b[c] * q[1]) / q[0];
            // the sum of squares left: S(c - a - b x)^2 needs S c^2, not kept - the line's own share of the variance
            // compares the two sides alike: the larger b^2 Sxx' (x's spread), the more the side explains
            rss -= b[c] * b[c] * (q[2] - q[1] * q[1] / q[0]);
        }
        if (!ok) continue;
        if (!have || rss < best) {
            have = true;
            best = rss;
            side_ = s == 0 ? 1.0f : -1.0f;
            for (int c = 0; c < 4; ++c) a_[c] = float(a[c]), b_[c] = float(b[c]);
        }
    }
}

uint32_t packShade(const float tint[3]) {
    uint32_t out = 1u << 31;
    for (int n = 0; n < 3; ++n)  // r, g, b from the low bits
        out |= uint32_t(std::clamp(int(tint[n] * 512.0f + 0.5f), 0, 1023)) << (n * 10);
    return out;
}

uint32_t shaded(uint32_t colour, uint32_t shade) {
    if (!(shade & (1u << 31))) return colour;
    uint32_t out = colour & 0xFF000000u;
    for (int n = 0; n < 3; ++n) {
        const float t = float((shade >> (n * 10)) & 1023u) / 512.0f;
        const float c = float((colour >> ((2 - n) * 8)) & 0xFF) * t;
        out |= uint32_t(std::clamp(c, 0.0f, 255.0f) + 0.5f) << ((2 - n) * 8);
    }
    return out;
}

uint32_t Learning::colourOf(uint32_t vertex) const {
    if (vertex < learnt_.size() && learnt_[vertex]) return learnt_[vertex] == 1u ? 0u : learnt_[vertex];
    if (!mesh_ || vertex >= mesh_->vertices.size()) return 0xFFFFFFFFu;
    const float* n = mesh_->vertices[vertex].normal;
    const float x = std::max(0.0f, side_ * (n[0] * toLight_[0] + n[1] * toLight_[1] + n[2] * toLight_[2]));
    uint32_t out = 0;
    for (int c = 0; c < 4; ++c)  // rounded by hand: lround was most of the far models' pass
        out |= uint32_t(std::clamp(a_[c] + b_[c] * x, 0.0f, 255.0f) + 0.5f) << (c * 8);
    return out;
}

}  // namespace uagfx::own_models
