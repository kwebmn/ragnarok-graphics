#include "core/shader_cache.hpp"

#include <algorithm>
#include <cstring>

namespace uagfx::shader_cache {
namespace {

constexpr uint32_t kMagic = 0x53474155;  // "UAGS"
constexpr uint32_t kFormat = 2;  // 3.0.27-beta.77: a key for each shader (1: one for the whole file)
constexpr size_t kHead = 12;     // magic, format, count
constexpr size_t kSum = 8;       // the whole file's hash at its end
constexpr size_t kLeast = 16;    // a shader's own bytes at least: its key and three lengths

uint64_t fnv(const void* data, size_t size, uint64_t h = 0xcbf29ce484222325ull) {  // FNV-1a, 64 bits
    const auto* p = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < size; ++i) h = (h ^ p[i]) * 0x100000001b3ull;
    return h;
}

void put(std::vector<uint8_t>& out, uint64_t v, int bytes) {  // little-endian
    for (int i = 0; i < bytes; ++i) out.push_back(uint8_t(v >> (8 * i)));
}

// Reads up to `end` and no further; once anything is missing, `ok` stays false.
struct Reader {
    const std::vector<uint8_t>& in;
    size_t end;
    size_t at = 0;
    bool ok = true;
    uint64_t get(int bytes) {
        if (!ok || end - at < size_t(bytes)) {
            ok = false;
            return 0;
        }
        uint64_t v = 0;
        for (int i = 0; i < bytes; ++i) v |= uint64_t(in[at + size_t(i)]) << (8 * i);
        at += size_t(bytes);
        return v;
    }
    const uint8_t* take(size_t n) {
        if (!ok || end - at < n) {
            ok = false;
            return nullptr;
        }
        const uint8_t* p = in.data() + at;
        at += n;
        return p;
    }
};

}  // namespace

std::string profileOf(const std::string& profile, bool safe) { return safe ? profile + "+safe" : profile; }

bool matches(const Shader& s, const std::string& entry, const std::string& profile, bool& safe) {
    if (s.entry != entry) return false;
    safe = s.profile == profile + "+safe";
    return safe || s.profile == profile;
}

uint64_t keyOf(const std::string& source) {
    // With what else decides the code: the optimisation levels compile() tries in turn (0.39.2).
    static const char kSettings[] = "uaro-graphics shaders: optimisation 3, then 1, then none";
    return fnv(source.data(), source.size(), fnv(kSettings, sizeof kSettings - 1));
}

uint64_t keyOfState(const std::vector<uint8_t>& base, const std::string& source) {
    if (base.empty()) return 0;
    // What puts a state's values in: these parts of the text and shader_variants' macros (others - another number here)
    static const char kStates[] = "uaro-graphics states' draw shaders: 1";
    uint64_t h = fnv(kStates, sizeof kStates - 1);
    for (size_t from = source.find("UAGFX_FIXED"); from != std::string::npos;) {
        const size_t to = std::min(source.find("#endif", from), source.size());
        h = fnv(source.data() + from, to - from, h);
        from = source.find("UAGFX_FIXED", to);
    }
    h = fnv(base.data(), base.size(), h);
    return h ? h : 1;
}

std::vector<Shader> ofKey(const std::vector<Shader>& all, uint64_t key) {
    std::vector<Shader> out;
    for (const Shader& s : all)
        if (s.key == key) out.push_back(s);
    return out;
}

std::vector<uint8_t> toWrite(const std::vector<uint8_t>& kept, const std::vector<Shader>& shaders) {
    if (kept.empty() && shaders.empty()) return {};
    std::vector<uint8_t> file = pack(shaders);
    if (file == kept) file.clear();
    return file;
}

std::vector<uint8_t> pack(const std::vector<Shader>& shaders) {
    std::vector<uint8_t> out;
    put(out, kMagic, 4);
    put(out, kFormat, 4);
    put(out, shaders.size(), 4);
    for (const Shader& s : shaders) {
        put(out, s.key, 8);
        put(out, s.entry.size(), 2);
        out.insert(out.end(), s.entry.begin(), s.entry.end());
        put(out, s.profile.size(), 2);
        out.insert(out.end(), s.profile.begin(), s.profile.end());
        put(out, s.code.size(), 4);
        out.insert(out.end(), s.code.begin(), s.code.end());
    }
    put(out, fnv(out.data(), out.size()), int(kSum));  // a byte changed anywhere: nothing of it is used
    return out;
}

std::vector<Shader> unpack(const std::vector<uint8_t>& file) {
    if (file.size() < kHead + kSum) return {};
    const size_t body = file.size() - kSum;
    Reader sum{file, file.size(), body};
    if (sum.get(int(kSum)) != fnv(file.data(), body)) return {};
    Reader r{file, body};
    if (r.get(4) != kMagic || r.get(4) != kFormat) return {};
    const uint64_t count = r.get(4);
    if (count > body / kLeast) return {};
    std::vector<Shader> shaders(static_cast<size_t>(count));
    for (Shader& s : shaders) {
        s.key = r.get(8);
        const size_t entry = size_t(r.get(2));
        const uint8_t* e = r.take(entry);
        const size_t profile = size_t(r.get(2));
        const uint8_t* p = r.take(profile);
        const size_t code = size_t(r.get(4));
        const uint8_t* c = r.take(code);
        if (!r.ok) return {};
        s.entry.assign(reinterpret_cast<const char*>(e), entry);
        s.profile.assign(reinterpret_cast<const char*>(p), profile);
        s.code.assign(c, c + code);
    }
    if (!r.ok || r.at != body) return {};  // something after the shaders: not this file
    return shaders;
}

std::vector<Shader> merged(const std::vector<Shader>& first, const std::vector<Shader>& then) {
    std::vector<Shader> out = first;
    for (const Shader& s : then) {
        const std::string profile = s.profile.substr(0, s.profile.find('+'));
        bool safe = false;
        bool have = false;
        for (const Shader& f : first) have = have || matches(f, s.entry, profile, safe);
        if (!have) out.push_back(s);
    }
    return out;
}

}  // namespace uagfx::shader_cache
