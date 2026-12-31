#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>

// 3.0.5-beta.11 (R-455GWU: a third of the 32-bit game's thread in one std::unordered_map look-up on «Високі»):
// std::hash of a 64-bit number in a 32-bit build is its low half alone (libstdc++'s size_t is 32 bits there) - a key
// of two halves (a cell's x and z, a strip's group and texture) put every key of one z or one texture into one
// bucket, chains of hundreds. This mixes the whole number into a size_t (murmur3's finalizer).
namespace uagfx {

// a seed's bits spread evenly (splitmix64): the same number always for the same seed
constexpr uint64_t mix64(uint64_t x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

struct Hash64 {
    size_t operator()(uint64_t k) const {
        k ^= k >> 33;
        k *= 0xff51afd7ed558ccdull;
        k ^= k >> 33;
        k *= 0xc4ceb9fe1a85ec53ull;
        k ^= k >> 33;
        return size_t(k);
    }
    size_t operator()(int64_t k) const { return (*this)(uint64_t(k)); }
};

// 3.0.29-beta.52 (the audit 31.12, task 16): one number of all that a picture is made of, told value by value - another
// number, another picture. In place of the long strings the windows built each frame to see whether to draw again
class Key64 {
public:
    template <class... Values>
    Key64& all(const Values&... values) {
        (add(values), ...);
        return *this;
    }
    template <class Value>
    Key64& add(const Value& v) {
        if constexpr (std::is_convertible_v<Value, std::string>) {
            words(v);
        } else if constexpr (std::is_array_v<Value>) {
            for (const auto& each : v) add(each);
        } else if constexpr (std::is_floating_point_v<Value>) {
            const float f = float(v);
            uint32_t bits = 0;
            std::memcpy(&bits, &f, sizeof bits);
            mix(bits);
        } else if constexpr (std::is_pointer_v<Value>) {
            mix(uint64_t(reinterpret_cast<uintptr_t>(v)));
        } else {
            mix(uint64_t(v));
        }
        return *this;
    }
    uint64_t value() const { return h_; }

private:
    void mix(uint64_t v) { h_ = mix64(h_ ^ v); }
    void words(const std::string& s) {  // their length first: "ab", "c" is not "a", "bc"
        mix(s.size());
        for (size_t i = 0; i < s.size(); i += 8) {
            uint64_t eight = 0;
            std::memcpy(&eight, s.data() + i, s.size() - i < 8 ? s.size() - i : 8);
            mix(eight);
        }
    }
    uint64_t h_ = 0;
};

}  // namespace uagfx
