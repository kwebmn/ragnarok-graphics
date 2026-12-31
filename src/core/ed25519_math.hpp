#pragma once
#include <cstdint>
#include <cstring>

// 3.0.29-beta.47: what Ed25519 (RFC 8032) is made of - SHA-512 (FIPS 180-4), the field of 2^255-19 and the curve's
// points as TweetNaCl 20140427 has them (public domain: D. J. Bernstein, B. van Gastel, W. Janssen, T. Lange,
// P. Schwabe, S. Smetsers). core/ed25519 checks signatures with it; the tests sign with it (tests/ed25519_sign.hpp).
namespace uagfx::ed25519::math {

constexpr uint64_t kRound[80] = {
    0x428a2f98d728ae22ull, 0x7137449123ef65cdull, 0xb5c0fbcfec4d3b2full, 0xe9b5dba58189dbbcull,
    0x3956c25bf348b538ull, 0x59f111f1b605d019ull, 0x923f82a4af194f9bull, 0xab1c5ed5da6d8118ull,
    0xd807aa98a3030242ull, 0x12835b0145706fbeull, 0x243185be4ee4b28cull, 0x550c7dc3d5ffb4e2ull,
    0x72be5d74f27b896full, 0x80deb1fe3b1696b1ull, 0x9bdc06a725c71235ull, 0xc19bf174cf692694ull,
    0xe49b69c19ef14ad2ull, 0xefbe4786384f25e3ull, 0x0fc19dc68b8cd5b5ull, 0x240ca1cc77ac9c65ull,
    0x2de92c6f592b0275ull, 0x4a7484aa6ea6e483ull, 0x5cb0a9dcbd41fbd4ull, 0x76f988da831153b5ull,
    0x983e5152ee66dfabull, 0xa831c66d2db43210ull, 0xb00327c898fb213full, 0xbf597fc7beef0ee4ull,
    0xc6e00bf33da88fc2ull, 0xd5a79147930aa725ull, 0x06ca6351e003826full, 0x142929670a0e6e70ull,
    0x27b70a8546d22ffcull, 0x2e1b21385c26c926ull, 0x4d2c6dfc5ac42aedull, 0x53380d139d95b3dfull,
    0x650a73548baf63deull, 0x766a0abb3c77b2a8ull, 0x81c2c92e47edaee6ull, 0x92722c851482353bull,
    0xa2bfe8a14cf10364ull, 0xa81a664bbc423001ull, 0xc24b8b70d0f89791ull, 0xc76c51a30654be30ull,
    0xd192e819d6ef5218ull, 0xd69906245565a910ull, 0xf40e35855771202aull, 0x106aa07032bbd1b8ull,
    0x19a4c116b8d2d0c8ull, 0x1e376c085141ab53ull, 0x2748774cdf8eeb99ull, 0x34b0bcb5e19b48a8ull,
    0x391c0cb3c5c95a63ull, 0x4ed8aa4ae3418acbull, 0x5b9cca4f7763e373ull, 0x682e6ff3d6b2b8a3ull,
    0x748f82ee5defb2fcull, 0x78a5636f43172f60ull, 0x84c87814a1f0ab72ull, 0x8cc702081a6439ecull,
    0x90befffa23631e28ull, 0xa4506cebde82bde9ull, 0xbef9a3f7b2c67915ull, 0xc67178f2e372532bull,
    0xca273eceea26619cull, 0xd186b8c721c0c207ull, 0xeada7dd6cde0eb1eull, 0xf57d4f7fee6ed178ull,
    0x06f067aa72176fbaull, 0x0a637dc5a2c898a6ull, 0x113f9804bef90daeull, 0x1b710b35131c471bull,
    0x28db77f523047d84ull, 0x32caab7b40c72493ull, 0x3c9ebe0a15c9bebcull, 0x431d67c49c100d4cull,
    0x4cc5d4becb3e42b6ull, 0x597f299cfc657e2aull, 0x5fcb6fab3ad6faecull, 0x6c44198c4a475817ull};
constexpr uint64_t kStart[8] = {
    0x6a09e667f3bcc908ull, 0xbb67ae8584caa73bull, 0x3c6ef372fe94f82bull, 0xa54ff53a5f1d36f1ull,
    0x510e527fade682d1ull, 0x9b05688c2b3e6c1full, 0x1f83d9abfb41bd6bull, 0x5be0cd19137e2179ull};

inline uint64_t turned(uint64_t x, int by) { return x >> by | x << (64 - by); }

class Sha512 {
public:
    Sha512() { std::memcpy(h_, kStart, sizeof h_); }
    Sha512& add(const uint8_t* bytes, size_t n) {
        all_ += n;
        while (n) {
            const size_t room = sizeof part_ - held_, take = n < room ? n : room;
            std::memcpy(part_ + held_, bytes, take);
            held_ += take, bytes += take, n -= take;
            if (held_ == sizeof part_) block(), held_ = 0;
        }
        return *this;
    }
    void end(uint8_t out[64]) {
        const uint64_t bits = uint64_t(all_) * 8;
        const uint8_t one = 0x80, none = 0;
        add(&one, 1);
        while (held_ != 112) add(&none, 1);
        std::memset(part_ + 112, 0, 8);
        for (int i = 0; i < 8; ++i) part_[120 + i] = uint8_t(bits >> (56 - 8 * i));
        block();
        for (int i = 0; i < 64; ++i) out[i] = uint8_t(h_[i / 8] >> (56 - 8 * (i % 8)));
    }

private:
    void block() {
        uint64_t w[80], v[8];
        for (int i = 0; i < 16; ++i) {
            w[i] = 0;
            for (int k = 0; k < 8; ++k) w[i] = w[i] << 8 | part_[8 * i + k];
        }
        for (int i = 16; i < 80; ++i)
            w[i] = w[i - 16] + (turned(w[i - 15], 1) ^ turned(w[i - 15], 8) ^ w[i - 15] >> 7) + w[i - 7] +
                   (turned(w[i - 2], 19) ^ turned(w[i - 2], 61) ^ w[i - 2] >> 6);
        std::memcpy(v, h_, sizeof v);
        for (int i = 0; i < 80; ++i) {
            const uint64_t a = v[0], e = v[4];
            const uint64_t t1 = v[7] + (turned(e, 14) ^ turned(e, 18) ^ turned(e, 41)) + ((e & v[5]) ^ (~e & v[6])) +
                                kRound[i] + w[i];
            const uint64_t t2 =
                (turned(a, 28) ^ turned(a, 34) ^ turned(a, 39)) + ((a & v[1]) ^ (a & v[2]) ^ (v[1] & v[2]));
            std::memmove(v + 1, v, 7 * sizeof v[0]);
            v[4] += t1;
            v[0] = t1 + t2;
        }
        for (int i = 0; i < 8; ++i) h_[i] += v[i];
    }
    uint64_t h_[8];
    uint8_t part_[128];
    size_t held_ = 0, all_ = 0;
};

using Field = int64_t[16];  // a number under 2^255-19 in sixteen parts of 16 bits, not all carried

constexpr Field kNone = {}, kOne = {1},
                kD = {0x78a3, 0x1359, 0x4dca, 0x75eb, 0xd8ab, 0x4141, 0x0a4d, 0x0070,
                      0xe898, 0x7779, 0x4079, 0x8cc7, 0xfe73, 0x2b6f, 0x6cee, 0x5203},
                k2D = {0xf159, 0x26b2, 0x9b94, 0xebd6, 0xb156, 0x8283, 0x149a, 0x00e0,
                       0xd130, 0xeef3, 0x80f2, 0x198e, 0xfce7, 0x56df, 0xd9dc, 0x2406},
                kBaseX = {0xd51a, 0x8f25, 0x2d60, 0xc956, 0xa7b2, 0x9525, 0xc760, 0x692c,
                          0xdc5c, 0xfdd6, 0xe231, 0xc0a4, 0x53fe, 0xcd6e, 0x36d3, 0x2169},
                kBaseY = {0x6658, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666,
                          0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666},
                kRootOfMinusOne = {0xa0b0, 0x4a0e, 0x1b27, 0xc4ee, 0xe478, 0xad2f, 0x1806, 0x2f43,
                                   0xd7a7, 0x3dfb, 0x0099, 0x2b4d, 0xdf0b, 0x4fc1, 0x2480, 0x2b83};
// the order of the base point: 2^252 + 27742317777372353535851937790883648493, its lowest byte first
constexpr int64_t kOrder[32] = {0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58, 0xd6, 0x9c, 0xf7,
                                0xa2, 0xde, 0xf9, 0xde, 0x14, 0,    0,    0,    0,    0,    0,
                                0,    0,    0,    0,    0,    0,    0,    0,    0,    0x10};

inline void set(Field to, const Field from) { std::memcpy(to, from, sizeof(Field)); }

inline void carry(Field o) {
    for (int i = 0; i < 16; ++i) {
        o[i] += 65536;
        const int64_t c = o[i] >> 16;
        if (i < 15)
            o[i + 1] += c - 1;
        else
            o[0] += 38 * (c - 1);
        o[i] -= c * 65536;
    }
}

inline void swapIf(Field p, Field q, int b) {
    const int64_t c = ~(int64_t(b) - 1);
    for (int i = 0; i < 16; ++i) {
        const int64_t t = c & (p[i] ^ q[i]);
        p[i] ^= t, q[i] ^= t;
    }
}

inline void pack(uint8_t out[32], const Field n) {
    Field m, t;
    set(t, n);
    carry(t), carry(t), carry(t);
    for (int j = 0; j < 2; ++j) {
        m[0] = t[0] - 0xffed;
        for (int i = 1; i < 15; ++i) {
            m[i] = t[i] - 0xffff - ((m[i - 1] >> 16) & 1);
            m[i - 1] &= 0xffff;
        }
        m[15] = t[15] - 0x7fff - ((m[14] >> 16) & 1);
        const int b = int((m[15] >> 16) & 1);
        m[14] &= 0xffff;
        swapIf(t, m, 1 - b);
    }
    for (int i = 0; i < 16; ++i) out[2 * i] = uint8_t(t[i]), out[2 * i + 1] = uint8_t(t[i] >> 8);
}

inline void unpack(Field o, const uint8_t n[32]) {
    for (int i = 0; i < 16; ++i) o[i] = n[2 * i] + int64_t(n[2 * i + 1]) * 256;
    o[15] &= 0x7fff;
}

inline bool same(const Field a, const Field b) {
    uint8_t c[32], d[32];
    pack(c, a), pack(d, b);
    return std::memcmp(c, d, 32) == 0;
}

inline int odd(const Field a) {
    uint8_t d[32];
    pack(d, a);
    return d[0] & 1;
}

inline void plus(Field o, const Field a, const Field b) {
    for (int i = 0; i < 16; ++i) o[i] = a[i] + b[i];
}

inline void minus(Field o, const Field a, const Field b) {
    for (int i = 0; i < 16; ++i) o[i] = a[i] - b[i];
}

inline void times(Field o, const Field a, const Field b) {
    int64_t t[31] = {};
    for (int i = 0; i < 16; ++i)
        for (int j = 0; j < 16; ++j) t[i + j] += a[i] * b[j];
    for (int i = 0; i < 15; ++i) t[i] += 38 * t[i + 16];
    std::memcpy(o, t, sizeof(Field));
    carry(o), carry(o);
}

inline void inverse(Field o, const Field n) {
    Field c;
    set(c, n);
    for (int a = 253; a >= 0; --a) {
        times(c, c, c);
        if (a != 2 && a != 4) times(c, c, n);
    }
    set(o, c);
}

inline void power2523(Field o, const Field n) {  // n^(2^252 - 3)
    Field c;
    set(c, n);
    for (int a = 250; a >= 0; --a) {
        times(c, c, c);
        if (a != 1) times(c, c, n);
    }
    set(o, c);
}

struct Point {
    Field x, y, z, t;
};

inline void add(Point& p, const Point& q) {
    Field a, b, c, d, t, e, f, g, h;
    minus(a, p.y, p.x), minus(t, q.y, q.x), times(a, a, t);
    plus(b, p.x, p.y), plus(t, q.x, q.y), times(b, b, t);
    times(c, p.t, q.t), times(c, c, k2D);
    times(d, p.z, q.z), plus(d, d, d);
    minus(e, b, a), minus(f, d, c), plus(g, d, c), plus(h, b, a);
    times(p.x, e, f), times(p.y, h, g), times(p.z, g, f), times(p.t, e, h);
}

inline void swapIf(Point& p, Point& q, int b) {
    swapIf(p.x, q.x, b), swapIf(p.y, q.y, b), swapIf(p.z, q.z, b), swapIf(p.t, q.t, b);
}

inline void pack(uint8_t out[32], const Point& p) {
    Field x, y, z;
    inverse(z, p.z);
    times(x, p.x, z), times(y, p.y, z);
    pack(out, y);
    out[31] = uint8_t(out[31] ^ odd(x) << 7);
}

inline void times(Point& p, Point q, const uint8_t s[32]) {  // p = s q
    set(p.x, kNone), set(p.y, kOne), set(p.z, kOne), set(p.t, kNone);
    for (int i = 255; i >= 0; --i) {
        const int b = s[i / 8] >> (i & 7) & 1;
        swapIf(p, q, b);
        add(q, p), add(p, Point(p));
        swapIf(p, q, b);
    }
}

inline void timesBase(Point& p, const uint8_t s[32]) {
    Point q;
    set(q.x, kBaseX), set(q.y, kBaseY), set(q.z, kOne);
    times(q.t, kBaseX, kBaseY);
    times(p, q, s);
}

inline void underOrder(uint8_t out[32], int64_t x[64]) {  // x modulo the order of the base point
    for (int i = 63; i >= 32; --i) {
        int64_t c = 0;
        int j = i - 32;
        for (; j < i - 12; ++j) {
            x[j] += c - 16 * x[i] * kOrder[j - (i - 32)];
            c = (x[j] + 128) >> 8;
            x[j] -= c * 256;
        }
        x[j] += c;
        x[i] = 0;
    }
    int64_t c = 0;
    const int64_t top = x[31] >> 4;
    for (int j = 0; j < 32; ++j) {
        x[j] += c - top * kOrder[j];
        c = x[j] >> 8;
        x[j] &= 255;
    }
    for (int j = 0; j < 32; ++j) x[j] -= c * kOrder[j];
    for (int i = 0; i < 32; ++i) {
        x[i + 1] += x[i] >> 8;
        out[i] = uint8_t(x[i] & 255);
    }
}

inline void underOrder(uint8_t hash[64]) {
    int64_t x[64];
    for (int i = 0; i < 64; ++i) x[i] = hash[i];
    underOrder(hash, x);
}

// The point of its 32 bytes with its x the other way; false: no point of the curve has them
inline bool unpackOpposite(Point& r, const uint8_t p[32]) {
    Field t, check, num, den, den2, den4, den6;
    set(r.z, kOne);
    unpack(r.y, p);
    times(num, r.y, r.y), times(den, num, kD);
    minus(num, num, r.z), plus(den, r.z, den);
    times(den2, den, den), times(den4, den2, den2), times(den6, den4, den2);
    times(t, den6, num), times(t, t, den);
    power2523(t, t);
    times(t, t, num), times(t, t, den), times(t, t, den), times(r.x, t, den);
    times(check, r.x, r.x), times(check, check, den);
    if (!same(check, num)) times(r.x, r.x, kRootOfMinusOne);
    times(check, r.x, r.x), times(check, check, den);
    if (!same(check, num)) return false;
    if (odd(r.x) == p[31] >> 7) minus(r.x, kNone, r.x);
    times(r.t, r.x, r.y);
    return true;
}

}  // namespace uagfx::ed25519::math
