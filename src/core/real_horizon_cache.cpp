#include "core/real_horizon_cache.hpp"

#include <libdeflate.h>

#include <cstdio>
#include <cstring>

namespace uagfx::realhz {
namespace {

constexpr char kMagic[4] = {'U', 'A', 'H', 'Z'};

void put32(std::string& out, uint32_t v) {
    for (int k = 0; k < 4; ++k) out += char((v >> (8 * k)) & 255);
}

bool get32(const std::string& in, size_t& at, uint32_t& v) {
    if (at + 4 > in.size()) return false;
    v = 0;
    for (int k = 0; k < 4; ++k) v |= uint32_t(uint8_t(in[at + size_t(k)])) << (8 * k);
    at += 4;
    return true;
}

void putLayer(std::string& out, const std::vector<uint8_t>& raw) {
    libdeflate_compressor* c = libdeflate_alloc_compressor(6);
    std::vector<uint8_t> packed(c ? libdeflate_deflate_compress_bound(c, raw.size()) : 0);
    const size_t n = c ? libdeflate_deflate_compress(c, raw.data(), raw.size(), packed.data(), packed.size()) : 0;
    if (c) libdeflate_free_compressor(c);
    put32(out, uint32_t(n));
    out.append(reinterpret_cast<const char*>(packed.data()), n);
}

bool getLayer(const std::string& in, size_t& at, std::vector<uint8_t>& raw) {
    uint32_t n = 0;
    if (!get32(in, at, n) || n == 0 || at + n > in.size()) return false;
    libdeflate_decompressor* d = libdeflate_alloc_decompressor();
    if (!d) return false;
    size_t got = 0;
    const libdeflate_result r = libdeflate_deflate_decompress(d, in.data() + at, n, raw.data(), raw.size(), &got);
    libdeflate_free_decompressor(d);
    at += n;
    return r == LIBDEFLATE_SUCCESS && got == raw.size();
}

}  // namespace

std::string cacheKey(int version, float k, uint64_t sheetHash, const std::vector<std::string>& neighbourStamps, int w,
                     int h) {
    char head[96];
    std::snprintf(head, sizeof head, "v%d k%.2f sheet%016llx %dx%d", version, double(k),
                  static_cast<unsigned long long>(sheetHash), w, h);
    std::string key = head;
    for (const std::string& s : neighbourStamps) key += ";" + s;
    return key;
}

std::string encode(const std::string& key, const Strip& s) {
    std::string out(kMagic, 4);
    put32(out, uint32_t(key.size()));
    out += key;
    put32(out, uint32_t(s.w));
    put32(out, uint32_t(s.h));
    putLayer(out, s.land);
    putLayer(out, s.light);
    return out;
}

bool decode(const std::string& bytes, const std::string& key, Strip& out) {
    if (bytes.size() < 16 || std::memcmp(bytes.data(), kMagic, 4) != 0) return false;
    size_t at = 4;
    uint32_t kn = 0, w = 0, h = 0;
    if (!get32(bytes, at, kn) || at + kn > bytes.size() || bytes.compare(at, kn, key) != 0 || kn != key.size())
        return false;
    at += kn;
    if (!get32(bytes, at, w) || !get32(bytes, at, h) || w == 0 || h == 0 || w > 16384 || h > 4096) return false;
    Strip s;
    begin(s, int(w), int(h));
    if (!getLayer(bytes, at, s.land) || !getLayer(bytes, at, s.light)) return false;
    out = std::move(s);
    return true;
}

}  // namespace uagfx::realhz
