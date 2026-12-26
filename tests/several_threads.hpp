#pragma once
// 3.0.27-beta.70 (F167): helpers for a test of what several threads work out (core/parallel.hpp) - who runs a round's
// bodies in another order or at once, and whether two meshes are the very same
#include <algorithm>
#include <cstring>

#include "core/parallel.hpp"
#include "core/terrain.hpp"
#include "real_horizon_pool.hpp"

// the last of them first: no body may count on those before it. rounds: how many were asked for
inline uagfx::parallel::For backwards(int* rounds = nullptr) {
    return [rounds](size_t count, const std::function<void(size_t)>& body) {
        if (rounds) ++*rounds;
        for (size_t k = count; k-- > 0;) body(k);
    };
}

inline bool sameMesh(const uagfx::terrain::Mesh& a, const uagfx::terrain::Mesh& b) {
    using namespace uagfx::terrain;
    const auto bytes = [](const auto& p, const auto& q) {  // (no gaps in either)
        return p.size() == q.size() && (p.empty() || !std::memcmp(p.data(), q.data(), p.size() * sizeof p[0]));
    };
    return bytes(a.vertices, b.vertices) && bytes(a.indices, b.indices) && bytes(a.chunks, b.chunks) &&
           std::equal(a.batches.begin(), a.batches.end(), b.batches.begin(), b.batches.end(),
                      [](const Batch& p, const Batch& q) {
                          return p.texture == q.texture && p.layer == q.layer && p.firstVertex == q.firstVertex &&
                                 p.vertexCount == q.vertexCount && p.firstIndex == q.firstIndex &&
                                 p.indexCount == q.indexCount;
                      });
}
