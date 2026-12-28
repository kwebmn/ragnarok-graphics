#include "core/hang_policy.hpp"

#include "core/bridge_protocol.hpp"

namespace uagfx::hangpolicy {
namespace {

bool textureMessage(uint32_t message) {
    return message == uint32_t(bridge::Msg::CreateTexture) || message == uint32_t(bridge::Msg::ReleaseTexture);
}

}  // namespace

const std::vector<uint64_t>& tellsFor(uint32_t message) {
    static const std::vector<uint64_t> texture = {1000, 2000, 6000, 20000}, other = {2000, 6000, 20000};
    // 3.0.28-beta.6: a present that stands 2.03 s was over before its tell at 2 s could look
    static const std::vector<uint64_t> present = {700, 2000, 6000, 20000};
    return textureMessage(message) ? texture : message == uint32_t(bridge::Msg::Present) ? present : other;
}

bool dumpAt(uint32_t message, size_t tell, bool dumped) { return textureMessage(message) && tell == 0 && !dumped; }

Inside insideBy(uint64_t cpuMs, uint64_t wallMs) {
    return wallMs && cpuMs * 2 >= wallMs ? Inside::Busy : Inside::Waiting;
}

}  // namespace uagfx::hangpolicy
