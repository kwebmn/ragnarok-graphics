#include "win/gpu/own_sea.hpp"

#include <algorithm>
#include <cmath>

#include "core/quad_batch.hpp"
#include "core/water.hpp"
#include "win/gpu/threads.hpp"

namespace uagfx::gpu::ownsea {
namespace {

constexpr size_t kJobs = 16;  // 3.0.24-beta.77: the threads' runs of a picture's water

}  // namespace

size_t make(const OwnGround& g, const Look& look, uint32_t texture, const DrawSetup& st, Making& m, FrameRecord& rec) {
    const own_ground::Shading& shading = *look.shading;
    const bool fogged = shading.fogged();
    const uint32_t plain = shading.specularAt(0.0f), colour = look.colour;
    const own_ground::View& view = look.view;
    const camera::Projection& p = look.p;
    const float* const sign = look.sign;
    const float from = look.from, mostDepth = look.mostDepth, squeeze = look.squeeze;
    const bool oneSea = look.oneSea, seaPast = look.seaPast;
    const int phase = look.phase;
    const terrain::Mesh& mesh = g.water;
    const terrain::Mesh& ours = oneSea ? g.waterFlat : mesh;
    const size_t oursCount = oneSea ? ours.chunks.size() : std::min(g.nearWaterFrom, mesh.chunks.size());
    rec.reset();
    const uint32_t state = rec.addState(st);
    m.verts.clear();
    m.idx.clear();
    size_t triangles = 0;
    const auto emit = [&] {
        if (!m.idx.empty()) {
            DrawCmd cmd;
            cmd.state = state;
            cmd.texture[0] = texture;
            cmd.primitive = d3d7::PT_TRIANGLELIST;
            cmd.fvf = d3d7::FVF_TL1;
            rec.draw(cmd, m.verts.data(), uint32_t(m.verts.size()), m.idx.data(),
                            uint32_t(m.idx.size()));
        }
        m.verts.clear();
        m.idx.clear();
    };
    // 3.0.24-beta.77 (R-EE2R7D: the own water 1.08 ms a picture): the chunks in view found first, their triangles made
    // on the own ground's threads (a job a run of them, in their order), then put into the draws in that order
    std::vector<Making::Seen>& inView = m.inView;
    inView.clear();
    const size_t oursThenTheirs = oursCount + (mesh.chunks.size() - std::min(g.nearWaterFrom, mesh.chunks.size()));
    for (size_t n = 0; n < oursThenTheirs; ++n) {
        // 3.0.24-beta.129: ours first (joined in one sea), then the neighbours' of the water's own mesh
        const bool theirs = n >= oursCount;
        const terrain::Mesh& chunksOf = theirs ? mesh : ours;
        const size_t chunk = theirs ? g.nearWaterFrom + (n - oursCount) : n;
        const terrain::Chunk& box = chunksOf.chunks[chunk];
        // 3.0.24-beta.62: the neighbours' water (the near ring's, after ours) from just past the near plane - the
        // game lays none of it; ours from the far plane (or the sight). Theirs flat (rectangles of many cells:
        // nearring::waterOf), cut where the fog begins and ends too, as the sea's frame
        Making::Seen s;
        s.mesh = &chunksOf;
        s.chunk = uint32_t(chunk);
        s.theirs = theirs;
        if (look.hidePart == (s.theirs ? 3 : 4)) continue;  // 3.0.24-beta.96: [view3d] hide_part
        s.start = s.theirs || oneSea ? p.nearZ + 0.5f : from;  // 3.0.24-beta.129: one sea's ours from the camera too
        s.cutCount = own_ground::pastCuts(s.start, squeeze, s.cuts);
        if ((s.theirs || oneSea) && fogged && std::fabs(shading.fogB()) > 1e-6f)
            for (const float alpha : {255.0f, 0.0f}) {
                const float fogAt = (alpha - shading.fogA()) / shading.fogB();
                if (std::isfinite(fogAt) && fogAt > s.start + 1.0f && fogAt < 1.0e6f && s.cutCount < 4)
                    s.cuts[s.cutCount++] = fogAt;
            }
        for (int a = 1; a < s.cutCount; ++a)  // in order (the fog's after the first: past its start)
            for (int b = a; b > 0 && s.cuts[b] < s.cuts[b - 1]; --b) std::swap(s.cuts[b], s.cuts[b - 1]);
        float flo[3] = {box.lo[0], box.lo[1], box.lo[2]}, fhi[3] = {box.hi[0], box.hi[1], box.hi[2]};
        own_ground::bendBox(look.bend, flo, fhi);  // 3.0.24-beta.78: grown down by the bend
        float lo[3], hi[3];
        for (int a = 0; a < 3; ++a) {
            lo[a] = std::min(flo[a] * sign[a], fhi[a] * sign[a]);
            hi[a] = std::max(flo[a] * sign[a], fhi[a] * sign[a]);
        }
        float nearest = 0.0f, farthest = 0.0f;
        if (!own_ground::boxInView(view, p, look.width, look.height, lo, hi, mostDepth, nearest, &farthest) ||
            farthest < s.start)
            continue;  // none of it past where it begins: the game's own
        inView.push_back(s);
    }
    // a job's piece with room for so many corners more
    const auto pieceFor = [](Making::Job& job, size_t corners) -> Making::Piece& {
        if (job.used == 0 || job.pieces[job.used - 1].verts.size() + corners > 65535) {
            if (job.used == job.pieces.size()) job.pieces.emplace_back();
            job.pieces[job.used].verts.clear();
            job.pieces[job.used].idx.clear();
            ++job.used;
        }
        return job.pieces[job.used - 1];
    };
    const auto doChunk = [&](Making::Job& job, const Making::Seen& s) {
        const terrain::Mesh& mesh = *s.mesh;  // 3.0.24-beta.129: ours joined (one sea) or the water's own
        const terrain::Chunk& box = mesh.chunks[s.chunk];
        const terrain::Batch& bt = mesh.batches[box.firstBatch];
        for (uint32_t i = bt.firstIndex; i + 3 <= bt.firstIndex + bt.indexCount; i += 3) {
            const terrain::Vertex* tv[3];
            float c[3][3];
            for (int k = 0; k < 3; ++k) {
                tv[k] = &mesh.vertices[bt.firstVertex + mesh.indices[i + size_t(k)]];
                const int gx = int(std::lround(tv[k]->pos[0] / g.zoom + float(g.width) / 2.0f));
                const int gy = int(std::lround(tv[k]->pos[2] / g.zoom + float(g.height) / 2.0f));
                // its waves over its own level (3.0.24-beta.62: a neighbour's flat at its own, ours at the map's);
                // 3.0.24-beta.99 (a dashed slit along payon's river seam where the game's wave dipped by a flat
                // neighbour): a neighbour's corner on our outline waved as the game waves its own water there;
                // 3.0.24-beta.100: and inside it (the water over our healed lids, by the game's own)
                int ex = 0, ey = 0;
                const bool seam = s.theirs && own_ground::gridCorner(tv[k]->pos, g.zoom, g.width, g.height, ex, ey);
                // 3.0.24-beta.129: one sea flat all over - its waves on its face (water_ps), none by its corners
                const float y = oneSea || (s.theirs && !seam)
                                    ? tv[k]->pos[1]
                                    : water::waveAt(seam ? ex : gx, seam ? ey : gy, g.wavePitch, phase, tv[k]->pos[1],
                                                    g.waveHeight);
                const float drop = own_ground::bendDrop(look.bend, tv[k]->pos[0], tv[k]->pos[2]);  // .24-b78
                const float w[3] = {tv[k]->pos[0] * sign[0], (y + drop) * sign[1], tv[k]->pos[2] * sign[2]};
                own_ground::toView(view, w, c[k]);
            }
            const float zd[3] = {c[0][2], c[1][2], c[2][2]};
            if (zd[0] < s.start && zd[1] < s.start && zd[2] < s.start) continue;  // the game's own
            // its pieces past its start, none across the squeeze (3.0.24-beta.62)
            own_ground::DepthPiece pieces[own_ground::kMostDepthPieces];
            const int made = own_ground::cutByDepths(zd, s.cuts, s.cutCount, pieces);
            for (int pc = 0; pc < made; ++pc) {
                const own_ground::DepthPiece& piece = pieces[pc];
                const int corners = piece.corners;
                if (piece.band < 1 || corners < 3) continue;
                Making::Piece& into = pieceFor(job, size_t(corners));
                const size_t base = into.verts.size();
                bool ok = true;
                for (int q = 0; q < corners && ok; ++q) {
                    float at[3] = {0, 0, 0}, u = 0.0f, v = 0.0f;
                    for (int k = 0; k < 3; ++k) {
                        for (int a = 0; a < 3; ++a) at[a] += piece.share[q][k] * c[k][a];
                        u += piece.share[q][k] * tv[k]->uv[0];
                        v += piece.share[q][k] * tv[k]->uv[1];
                    }
                    own_ground::Tl2 placed;
                    ok = own_ground::placeView(p, at, placed);
                    own_ground::Tl1 t{};
                    t.x = placed.x, t.y = placed.y, t.z = placed.z, t.rhw = placed.rhw;
                    t.diffuse = colour;
                    t.specular = fogged ? shading.specularAt(at[2]) : plain;
                    t.u = u, t.v = v;
                    into.verts.push_back(t);
                }
                if (!ok) {
                    into.verts.resize(base);
                    continue;
                }
                for (int q = 1; q + 1 < corners; ++q) {  // a fan round the first corner
                    into.idx.push_back(uint16_t(base));
                    into.idx.push_back(uint16_t(base + size_t(q)));
                    into.idx.push_back(uint16_t(base + size_t(q) + 1));
                    ++job.triangles;
                }
            }
        }
    };
    // 3.0.20-beta.31 (the owner's «6,7,8,9», 6 and 7): in the 3D view the sea past the map's wet edges
    // (outskirts::seaFrame, four quads round the map) at every depth - the game has none there: each triangle cut at
    // the near plane, then where the depth is squeezed (one depth each piece, as the own ground's); its picture every
    // four cells, as the game's water's
    // 3.0.27-beta.45: and in the game's own view with the neighbours drawn (seaPast)
    const std::vector<float>& frame = g.seaFrame;
    const float tile = 1.0f / (4.0f * g.zoom);
    // 3.0.27-beta.43: on from our water's picture (a tile every four of our cells from the map's corner), not from
    // the map's middle - half a tile off where half the map is no multiple of four
    const float phaseU = float(g.width) * 0.125f, phaseV = float(g.height) * 0.125f;
    // the depths its triangles are cut at, ascending: where the depth is squeezed, where the fog begins and ends
    float seaCuts[own_ground::kMostDepthCuts] = {squeeze, 0.0f, 0.0f, 0.0f};  // .62: not `from` (the sight)
    int seaCutCount = 1;
    // 3.0.27-beta.58 (own_ground::seaBlocksOf): its squares in view alone, on the same threads
    std::vector<uint32_t>& seaInView = m.seaInView;
    seaInView.clear();
    if (seaPast) {
        if (fogged && std::fabs(shading.fogB()) > 1e-6f)
            for (const float alpha : {255.0f, 0.0f}) {
                const float at = (alpha - shading.fogA()) / shading.fogB();
                if (std::isfinite(at) && at > p.nearZ + 1.0f && at < 1.0e6f) seaCuts[seaCutCount++] = at;
            }
        for (int a = 1; a < seaCutCount; ++a)  // three at most: put in order by hand
            for (int b = a; b > 0 && seaCuts[b] < seaCuts[b - 1]; --b) std::swap(seaCuts[b], seaCuts[b - 1]);
        for (size_t k = 0; k < g.seaBlocks.size(); ++k) {
            const own_ground::SeaBlock& block = g.seaBlocks[k];
            float flo[3] = {block.lo[0], block.lo[1], block.lo[2]}, fhi[3] = {block.hi[0], block.hi[1], block.hi[2]};
            own_ground::bendBox(look.bend, flo, fhi);
            float lo[3], hi[3], nearest = 0.0f;
            for (int a = 0; a < 3; ++a) {
                lo[a] = std::min(flo[a] * sign[a], fhi[a] * sign[a]);
                hi[a] = std::max(flo[a] * sign[a], fhi[a] * sign[a]);
            }
            if (own_ground::boxInView(view, p, look.width, look.height, lo, hi, 1e30f, nearest))
                seaInView.push_back(uint32_t(k));
        }
    }
    const own_ground::Screen screen = own_ground::screenOf(p, look.width, look.height);
    const auto doSea = [&](Making::Job& job, const own_ground::SeaBlock& block) {
        for (size_t t = size_t(block.first) * 9; t < (size_t(block.first) + block.count) * 9; t += 9) {
            float c[3][3], f[3][3];
            for (int k = 0; k < 3; ++k) {
                for (int a = 0; a < 3; ++a) f[k][a] = frame[t + size_t(k) * 3 + size_t(a)];
                own_ground::bendPlace(look.bend, f[k]);  // 3.0.24-beta.78 (the frame in tiles: outskirts::kSeaTile)
                const float w[3] = {f[k][0] * sign[0], f[k][1] * sign[1], f[k][2] * sign[2]};
                own_ground::toView(view, w, c[k]);
            }
            if (own_ground::offScreen(screen, c)) continue;
            const float zd[3] = {c[0][2], c[1][2], c[2][2]};
            float front[4][3];
            const int n = own_ground::pastDepth(zd, p.nearZ + 0.5f, front);  // the part in front of the near plane
            for (int fan = 1; fan + 1 < n; ++fan) {
                const float* shares[3] = {front[0], front[fan], front[fan + 1]};
                float pc[3][3], pf[3][3];
                for (int k = 0; k < 3; ++k)
                    for (int a = 0; a < 3; ++a) {
                        pc[k][a] = shares[k][0] * c[0][a] + shares[k][1] * c[1][a] + shares[k][2] * c[2][a];
                        pf[k][a] = shares[k][0] * f[0][a] + shares[k][1] * f[1][a] + shares[k][2] * f[2][a];
                    }
                const float pz[3] = {pc[0][2], pc[1][2], pc[2][2]};
                // 3.0.20-beta.42 (the audit): cut where the depth is squeezed and where the fog's line begins and
                // ends too - across so large a triangle the fog went straight between its corners' clamped ends
                own_ground::DepthPiece pieces[own_ground::kMostDepthPieces];
                const int made = own_ground::cutByDepths(pz, seaCuts, seaCutCount, pieces);
                for (int piece = 0; piece < made; ++piece) {
                    const own_ground::DepthPiece& part = pieces[piece];
                    const int m = part.corners;
                    if (m < 3) continue;
                    Making::Piece& into = pieceFor(job, size_t(m));
                    const size_t base = into.verts.size();
                    bool ok = true;
                    for (int q = 0; q < m && ok; ++q) {
                        float at[3] = {0, 0, 0}, place[3] = {0, 0, 0};
                        for (int k = 0; k < 3; ++k)
                            for (int a = 0; a < 3; ++a) {
                                at[a] += part.share[q][k] * pc[k][a];
                                place[a] += part.share[q][k] * pf[k][a];
                            }
                        own_ground::Tl2 placed;
                        ok = own_ground::placeView(p, at, placed);
                        own_ground::Tl1 v{};
                        v.x = placed.x, v.y = placed.y, v.z = placed.z, v.rhw = placed.rhw;
                        v.diffuse = colour;
                        v.specular = fogged ? shading.specularAt(at[2]) : plain;
                        v.u = place[0] * tile + phaseU, v.v = place[2] * tile + phaseV;
                        into.verts.push_back(v);
                    }
                    if (!ok) {
                        into.verts.resize(base);
                        continue;
                    }
                    for (int q = 1; q + 1 < m; ++q) {
                        into.idx.push_back(uint16_t(base));
                        into.idx.push_back(uint16_t(base + size_t(q)));
                        into.idx.push_back(uint16_t(base + size_t(q) + 1));
                        ++job.triangles;
                    }
                }
            }
        }
    };
    const size_t water = inView.size(), all = water + seaInView.size();  // the sea's after the maps' own
    const size_t jobs = std::min(all, kJobs);
    if (m.jobs.size() < jobs) m.jobs.resize(jobs);
    parallelChunks(jobs, [&](size_t job) {
        Making::Job& out = m.jobs[job];
        out.used = out.triangles = 0;
        for (size_t s = all * job / jobs, last = all * (job + 1) / jobs; s < last; ++s)
            if (s < water)
                doChunk(out, inView[s]);
            else
                doSea(out, g.seaBlocks[seaInView[s - water]]);
    });
    for (size_t job = 0; job < jobs; ++job) {  // into the draws in the chunks' order (a draw 65535 corners at most)
        const Making::Job& out = m.jobs[job];
        for (size_t k = 0; k < out.used; ++k) {
            const Making::Piece& piece = out.pieces[k];
            if (piece.idx.empty()) continue;
            if (m.verts.size() + piece.verts.size() > 65535) emit();
            const size_t base = m.verts.size();
            m.verts.insert(m.verts.end(), piece.verts.begin(), piece.verts.end());
            for (const uint16_t i : piece.idx) m.idx.push_back(uint16_t(base + i));
        }
        triangles += out.triangles;
    }
    emit();
    return triangles;
}

void colours(const OwnGround& g, int which, size_t chunk, const Light& light, std::vector<uint32_t>& colours) {
    const own_ground::Shading& shading = *light.shading;
    const terrain::Mesh& mesh = meshOf(g, which);
    if (chunk >= mesh.chunks.size()) return;
    const terrain::Chunk& ch = mesh.chunks[chunk];
    const own_ground::Relief relief(light.sun, light.ambient, light.strength);
    for (uint32_t b = ch.firstBatch; b < ch.firstBatch + ch.batchCount; ++b) {
        const terrain::Batch& bt = mesh.batches[b];
        for (uint32_t v = bt.firstVertex; v < bt.firstVertex + bt.vertexCount; ++v) {
            const terrain::Vertex& tv = mesh.vertices[v];
            // 3.0.27-beta.47 (TestHD 22.12: bands of another light on the neighbours' slopes and along our edge): the
            // neighbours' ground and the land past the edges - the game's own light on them worked out as the map was
            // read (core/ring_colour, core/outskirts; before: the edge's colour times their slope's against the flat's,
            // the light laid twice), in the factors of the moment; a soft picture's alpha its own. In the smooth hills'
            // light as ours beside them, by the normals in their vertices
            if (which == 2 && !g.pitWalls) {
                const uint32_t game = own_ground::byFactors(tv.color, light.factors);
                const bool hill = light.on && !terrain::isWall(tv);
                colours[v] = hill ? own_ground::lighted(game, relief.at(tv.normal)) : game;
                continue;
            }
            if (which == 2) {  // 3.0.22-beta.22: a pit's wall - its floor's corner's times its own light
                const uint32_t floor = shading.landColour(tv.blend & 0xFFFFFFu);
                uint32_t c = floor & 0xFF000000u;
                for (int part = 0; part < 3; ++part) {
                    const float slope = float((tv.color >> (part * 8)) & 0xFFu) / 127.5f;
                    const float channel = float((floor >> (part * 8)) & 0xFF) * slope;
                    c |= uint32_t(std::clamp(int(channel + 0.5f), 0, 255)) << (part * 8);
                }
                colours[v] = c;
                continue;
            }
            // 3.0.7-beta.3 (R-YXZM7Y): a wall in the game's light on it (terrain::wallLight), not the ground's
            // beside it; 3.0.20-beta.80 (the owner: «засветление стен»): and in the factors the game draws its ground
            // with this moment (camera::groundFactors - the night, a dungeon's darkness), as its tops are in the
            // game's own corners' colours
            const bool wall = terrain::isWall(tv);
            uint32_t c =
                wall ? own_ground::byFactors(tv.color, light.factors) : shading.diffuseAt(tv.pos[0], tv.pos[2]);
            if (light.on && !wall) {  // 3.0.4-beta.26: the smooth hills' light; 3.0.4-beta.30 the corners' between
                const float share =
                    own_ground::lightAt(*light.corners, g.width, g.height, g.zoom, tv.pos[0], tv.pos[2]);
                c = own_ground::lighted(c, share);
            }
            // a neighbour's strip: its alpha how much the place is the neighbour's
            colours[v] = bt.layer == terrain::kNeighbour ? (c & 0xFFFFFFu) | (tv.color & 0xFF000000u) : c;
        }
    }
}

void bandFaces(const OwnGround& g, const FrameRecord& rec, const camera::Projection& p, const float viewToWorld[12],
               const map::Axes& axes, std::vector<uint32_t>& out) {
    out.clear();
    if (g.bandCells.empty()) return;
    const std::vector<DrawCmd>& draws = rec.draws();
    const std::vector<uint8_t>& vb = rec.vertexBytes();
    const float* m = viewToWorld;
    constexpr size_t kParts = 32;
    static std::vector<uint32_t> parts[kParts];  // (the renderer's thread's alone)
    parallelChunks(kParts, [&](size_t part) {
        std::vector<uint32_t>& found = parts[part];
        found.clear();
        for (size_t i = draws.size() * part / kParts; i < draws.size() * (part + 1) / kParts; ++i) {
            const DrawCmd& d = draws[i];
            if (d.fvf != d3d7::FVF_TL2) continue;
            const DrawSetup& s = rec.states()[d.state];
            if (s.ui || !s.zWrite) continue;
            if (d.vertexCount != 4 && !quadbatch::isBatch(d.vertexCount, d.indexCount)) continue;
            if (d.vertexOffset + size_t(d.vertexCount) * sizeof(own_ground::Tl2) > vb.size()) continue;
            const own_ground::Tl2* v = reinterpret_cast<const own_ground::Tl2*>(vb.data() + d.vertexOffset);
            for (uint32_t q = 0; q + 4 <= d.vertexCount; q += 4) {
                float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f};
                bool seen = true;
                for (uint32_t c = 0; c < 4 && seen; ++c) {
                    const own_ground::Tl2& at = v[q + c];
                    seen = at.rhw > 0.0f;
                    if (!seen) break;
                    const float vz = 1.0f / at.rhw, vx = (at.x - p.cx) * vz / p.f0, vy = (at.y - p.cy) * vz / p.f1;
                    const float x = (vx * m[0] + vy * m[3] + vz * m[6] + m[9]) * float(axes.x);
                    const float z = (vx * m[2] + vy * m[5] + vz * m[8] + m[11]) * float(axes.z);
                    lo[0] = std::min(lo[0], x), hi[0] = std::max(hi[0], x);
                    lo[1] = std::min(lo[1], z), hi[1] = std::max(hi[1], z);
                }
                if (seen && own_ground::bandFace(g.bandCells, g.width, g.height, g.zoom, lo, hi))
                    found.push_back(uint32_t(d.vertexOffset + size_t(q) * sizeof(own_ground::Tl2)));
            }
        }
    });
    for (const std::vector<uint32_t>& found : parts) out.insert(out.end(), found.begin(), found.end());
}

}  // namespace uagfx::gpu::ownsea
