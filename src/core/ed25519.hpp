#pragma once
#include <array>
#include <cstdint>
#include <string>

namespace uagfx::ed25519 {

// 3.0.29-beta.47 (the audit's task 10): signatures of Ed25519 (RFC 8032) checked - update.ini's (core/update_sign).
using Key = std::array<uint8_t, 32>;        // public
using Signature = std::array<uint8_t, 64>;
bool verify(const Signature& s, const std::string& message, const Key& key);

}  // namespace uagfx::ed25519
