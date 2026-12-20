#pragma once
#include <cstdint>

namespace uagfx::map_entry {

// 2.6.17, [connection]: the legacy client's way onto a map. Once a character is chosen the char server tells the map
// server to expect it (an auth node) and the client where the map is (0x71); the client connects - not waiting, so a
// connect that fails shows only in select()'s exceptions, which it never asks: a lost SYN left it waiting for nothing
// - sends CZ_ENTER and gives up after 15 s (CLoginMode state 0xc), then logs in again from the start. The uAthena map
// server loses the next entry's node while the old one lingers (chrif_authok): one slow entry turned into a loop of
// failed ones until the old node was gone - 90 s for a client that never came, 270 s for one that came and left,
// each with a sweep every 30 s ("works after several tries or ten minutes", the server left as it is) - the next
// selection held 125 s / 305 s. 3.0.27-beta.40 (R-KRM9B4: a refusal with code 8, then «the character's selection
// waits 272 s» - the player closed the game 14 s into it): the server's fix of 17.11 keeps no node past its session
// and holds a relogin until the account is offline (19.12: 143 held, median 4.5 s, the longest 12.1 s; 3 code 8 in
// 11 812 map logins) - 30 s from the entry's start, whether the client came or not.
constexpr uint32_t kPatientWaitMs = 60000;              // the client's wait for the map, patient (was 15000)
constexpr int kMaxReconnects = 4;                        // a failed connect made again, an entry's most
constexpr uint64_t kFailedEntryHoldMs = 30000;
// A client opened again soon after it was closed (Alt-F4): the map server keeps the closed session until the char
// server has saved it, and an entry before that is lost - the first selection waits till this long after the exit.
constexpr uint64_t kAfterExitMs = 30000;
// A hold the former client left (map-entry.txt: until when by the wall clock, in seconds): its milliseconds left, no
// more than the longest hold now (an older client's 305 s: 30 s)
constexpr uint64_t kLongestHoldMs = kFailedEntryHoldMs > kAfterExitMs ? kFailedEntryHoldMs : kAfterExitMs;
uint64_t carriedHoldMs(uint64_t untilWallS, uint64_t wallNowS);

enum class Step { None, Reconnect };

struct Seen {  // the client as the driver sees it this frame
    bool loginMode = false;   // its login and character screens are the game's mode
    int state = -1;           // their state
    bool connected = false;   // the map's connection made
    bool failed = false;      // its connect failed
};

class Guard {
public:
    // Once a frame (now in milliseconds): Reconnect - patient, the connect failed, tries left.
    Step frame(const Seen& s, uint64_t now, bool patient);
    // After an entry that failed: the next character's selection waits until its node is gone (0: none).
    uint64_t holdUntil() const { return holdUntil_; }
    bool holding(uint64_t now, bool pause) const { return pause && now < holdUntil_; }
    // A hold carried over (the client opened again: a failed entry's, or one after a quick restart): the later wins.
    void holdAtLeastUntil(uint64_t until) {
        if (until > holdUntil_) holdUntil_ = until;
    }

private:
    bool entering_ = false;
    uint64_t since_ = 0;   // the map's address had: its node made about then
    int reconnects_ = 0;
    uint64_t holdUntil_ = 0;
};

}  // namespace uagfx::map_entry
