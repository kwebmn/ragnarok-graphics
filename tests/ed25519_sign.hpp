#pragma once
#include <string>

#include "core/ed25519.hpp"
#include "core/ed25519_math.hpp"

// Signs with Ed25519 (RFC 8032, 5.1.6) - for the tests alone: update.ini is signed by tools/release_ini.py.
namespace fixture {

namespace ed25519 = uagfx::ed25519;

struct Signer {
    uint8_t number[32], salt[32];
    ed25519::Key key;

    explicit Signer(const std::array<uint8_t, 32>& seed) {
        using namespace ed25519::math;
        uint8_t h[64];
        Sha512().add(seed.data(), 32).end(h);
        h[0] &= 248, h[31] = uint8_t((h[31] & 127) | 64);
        std::memcpy(number, h, 32), std::memcpy(salt, h + 32, 32);
        Point p;
        timesBase(p, number);
        pack(key.data(), p);
    }

    ed25519::Signature sign(const std::string& message) const {
        using namespace ed25519::math;
        const uint8_t* bytes = reinterpret_cast<const uint8_t*>(message.data());
        uint8_t r[64], h[64];
        Sha512().add(salt, 32).add(bytes, message.size()).end(r);
        underOrder(r);
        Point p;
        timesBase(p, r);
        ed25519::Signature s{};
        pack(s.data(), p);
        Sha512().add(s.data(), 32).add(key.data(), 32).add(bytes, message.size()).end(h);
        underOrder(h);
        int64_t x[64] = {};
        for (int i = 0; i < 32; ++i) x[i] = r[i];
        for (int i = 0; i < 32; ++i)
            for (int j = 0; j < 32; ++j) x[i + j] += int64_t(h[i]) * number[j];
        underOrder(s.data() + 32, x);
        return s;
    }
};

// The tests' key (tests/test_update_sign.cpp stands it in place of the real ones) and an update.ini signed with it
inline const Signer& testSigner() {
    static const Signer s(std::array<uint8_t, 32>{{3, 0, 29, 47}});
    return s;
}

inline std::string signedIni(const std::string& text, const Signer& signer = testSigner()) {
    std::string h;
    for (uint8_t b : signer.sign(text)) h += "0123456789abcdef"[b >> 4], h += "0123456789abcdef"[b & 15];
    return text + "[sign]\r\nsig = " + h + "\r\n";
}

}  // namespace fixture
