#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "pad/core/bytes.hpp"

namespace uapad {

enum class Direction { ServerToClient, ClientToServer };

// Cuts a TCP byte stream into whole packets using the uAthena length tables.
class StreamFramer {
public:
    // rawPrefix: bytes at the very start of the stream that are not a packet
    // (the map server sends the 4-byte account id right after 0x009b).
    explicit StreamFramer(Direction dir, size_t rawPrefix = 0);

    // Appends complete packets to `out`. False while the stream is lost: at an id the table does not have, or at a
    // length that cannot be. 3.0.29-beta.65: the server's is looked for in what comes after - the first place from
    // which all of a read is cut into known packets, to its very end (the server sends whole packets, so most reads
    // end with one). The client's stays lost: what we add to it must stand at a packet's edge for certain.
    bool feed(const uint8_t* data, size_t n, std::vector<Bytes>& out);
    void lose();  // some of the stream was not seen (read on another thread)

    bool desynced() const { return lost_; }
    bool atBoundary() const { return !lost_ && buf_.empty() && prefixLeft_ == 0; }
    const Bytes& prefix() const { return prefix_; }
    uint16_t badId() const { return badId_; }          // where it was lost last (0: data not seen)
    unsigned losses() const { return losses_; }        // how many times
    size_t passedOver() const { return passedOver_; }  // bytes of no packet since it was lost last

private:
    int lengthOf(uint16_t id) const;
    // The length of the packet at the head of `p`: 0 - not all of it has come, -1 - no packet the table knows
    int headOf(const uint8_t* p, size_t n) const;
    void look(const uint8_t* p, size_t n, size_t from, std::vector<Bytes>& out);

    Direction dir_;
    size_t prefixLeft_;
    Bytes prefix_;
    Bytes buf_;
    bool lost_ = false;
    uint16_t badId_ = 0;
    unsigned losses_ = 0;
    size_t passedOver_ = 0;
};

}  // namespace uapad
