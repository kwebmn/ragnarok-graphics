#pragma once
#include <cstddef>
#include <cstdint>

// 3.0.29-beta.50: the numbers of a packet and of a file, the low byte first
namespace uagfx::bytes {

constexpr uint16_t rd16(const uint8_t* p, size_t at = 0) { return uint16_t(p[at] | p[at + 1] << 8); }
constexpr uint32_t rd32(const uint8_t* p, size_t at = 0) {
    return uint32_t(p[at]) | uint32_t(p[at + 1]) << 8 | uint32_t(p[at + 2]) << 16 | uint32_t(p[at + 3]) << 24;
}

}  // namespace uagfx::bytes
