#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace uagfx::bridge {

// 3.0.27-beta.50: a message's bytes from its writing to its end in the ring - its own all that time. One room served
// every message before: one begun while another waited to go in (by the thread the game loads a map's models on; by
// what is done while the ring is full) wrote over the one being sent - 3.0.27-beta.48's log of 22.12: a model's 18582
// bytes, the first sixteen of them a texture's. One begun inside another's life takes the next room; a room keeps its
// memory. Other threads are kept out by the caller (win/gpu/remote's Message holds the channel's sends).
class Outbox {
public:
    std::vector<uint8_t>& open() {  // empty; where it stands until its close()
        if (depth_ == rooms_.size()) rooms_.push_back(std::make_unique<std::vector<uint8_t>>());
        std::vector<uint8_t>& room = *rooms_[depth_++];
        room.clear();
        return room;
    }
    void close() {  // the last one opened
        if (depth_) --depth_;
    }
    size_t depth() const { return depth_; }

private:
    std::vector<std::unique_ptr<std::vector<uint8_t>>> rooms_;
    size_t depth_ = 0;
};

// Whether a card makes a texture so (Direct3D 11 and 12: 16384 a side; its levels down to 1x1 by the longer side). The
// numbers come over the bridge: another message's taken for them - 0x400001A5 levels - never reach the card's driver
inline bool textureMakes(int width, int height, int levels) {
    constexpr int kMostSide = 16384;
    if (width < 1 || height < 1 || width > kMostSide || height > kMostSide || levels < 1) return false;
    int most = 1;
    for (int side = width > height ? width : height; side > 1; side /= 2) ++most;
    return levels <= most;
}

}  // namespace uagfx::bridge
