#include "core/ed25519.hpp"

#include "core/ed25519_math.hpp"

namespace uagfx::ed25519 {

bool verify(const Signature& s, const std::string& message, const Key& key) {
    using namespace math;
    for (int i = 31; i >= 0; --i) {  // its number under the base point's order (RFC 8032, 5.1.7)
        if (s[size_t(32 + i)] < kOrder[i]) break;
        if (s[size_t(32 + i)] > kOrder[i] || i == 0) return false;
    }
    Point mine, theirs;
    if (!unpackOpposite(theirs, key.data())) return false;
    uint8_t hash[64], r[32];
    Sha512()
        .add(s.data(), 32)
        .add(key.data(), 32)
        .add(reinterpret_cast<const uint8_t*>(message.data()), message.size())
        .end(hash);
    underOrder(hash);
    times(mine, theirs, hash);
    timesBase(theirs, s.data() + 32);
    add(mine, theirs);
    pack(r, mine);
    return std::memcmp(r, s.data(), 32) == 0;
}

}  // namespace uagfx::ed25519
