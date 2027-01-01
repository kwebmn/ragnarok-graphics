#include "pad/core/proto/framer.hpp"

#include "pad/core/proto/packet_tables.hpp"

namespace uapad {

namespace {
constexpr size_t kMaxPacket = 0x8000;
}  // namespace

StreamFramer::StreamFramer(Direction dir, size_t rawPrefix) : dir_(dir), prefixLeft_(rawPrefix) {}

int StreamFramer::lengthOf(uint16_t id) const {
    // clif.c lists 0x0000 as 10 bytes, but nobody sends it: zero runs mean we lost the stream.
    if (id == 0) return 0;
    return dir_ == Direction::ServerToClient ? s2cLength(id) : c2sLength(id);
}

int StreamFramer::headOf(const uint8_t* p, size_t n) const {
    if (n < 2) return 0;
    int len = lengthOf(rd16(p, 0));
    if (len == 0) return -1;
    if (len < 0) {
        if (n < 4) return 0;
        len = rd16(p, 2);
        if (len < 4 || size_t(len) > kMaxPacket) return -1;
    }
    return size_t(len) <= n ? len : 0;
}

void StreamFramer::lose() {
    if (lost_) return;
    lost_ = true;
    badId_ = 0;
    ++losses_;
    passedOver_ = 0;
    prefixLeft_ = 0;
    buf_.clear();
}

void StreamFramer::look(const uint8_t* p, size_t n, size_t from, std::vector<Bytes>& out) {
    for (; from + 2 <= n; ++from) {
        size_t at = from, packets = 0;
        for (int len = 0; at < n && (len = headOf(p + at, n - at)) > 0; at += size_t(len)) ++packets;
        if (at != n || (from > 0 && packets < 2)) continue;  // one packet alone in the middle may be chance
        for (at = from; at < n;) {
            const size_t len = size_t(headOf(p + at, n - at));
            out.emplace_back(p + at, p + at + len);
            at += len;
        }
        passedOver_ += from;
        lost_ = false;
        return;
    }
    passedOver_ += n;
}

bool StreamFramer::feed(const uint8_t* data, size_t n, std::vector<Bytes>& out) {
    const bool server = dir_ == Direction::ServerToClient;
    if (lost_) {
        if (server) look(data, n, 0, out);
        return !lost_;
    }
    size_t i = 0;
    while (prefixLeft_ > 0 && i < n) {
        prefix_.push_back(data[i++]);
        --prefixLeft_;
    }
    buf_.insert(buf_.end(), data + i, data + n);
    size_t pos = 0;
    int len = 0;
    while ((len = headOf(buf_.data() + pos, buf_.size() - pos)) > 0) {
        out.emplace_back(buf_.begin() + long(pos), buf_.begin() + long(pos) + len);
        pos += size_t(len);
    }
    if (len == 0) {
        buf_.erase(buf_.begin(), buf_.begin() + long(pos));
        return true;
    }
    const Bytes rest(buf_.begin() + long(pos), buf_.end());
    lose();
    badId_ = rd16(rest.data(), 0);
    if (server) look(rest.data(), rest.size(), 1, out);
    return !lost_;
}

}  // namespace uapad
