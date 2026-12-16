#pragma once
#include <cstdint>

namespace uagfx::serverspot {

// 3.0.27-beta.11 (RO Classic+ idea 20, «Где вас видит сервер»; the owner 16.12 «можно сделать все»): [interface]
// server_position - the cell the server has the character in (the pad's world from the server's own answers: 0x0087's
// walk from -> to, 0x0088's fixes) marked on the ground (win/ground_marks) when the screen's character stands a cell
// or more away from it. Judged only once the server's walk is over (its path round the walls the pad's world does not
// know - it walks it straight) and the screen's character stands (its cell the same for two steps' time: still
// walking, it catches up); a split of kLongCells or more lasting kLongMs logged once - the reports' jerks in the log.
constexpr int kLongCells = 3;
constexpr uint64_t kLongMs = 1000;
constexpr uint64_t kStillMinMs = 300;  // the screen's character standing at least this long (else two steps' time)

int apart(int ax, int ay, int bx, int by);  // in steps: a diagonal one is one

class Watch {
public:
    // A frame: the screen's cell (sx, sy), the server's (vx, vy), whether the server still walks the character (its
    // walk's time not over) and its walk's ms a cell; true - the server's spot drawn
    bool frame(int sx, int sy, int vx, int vy, bool serverWalking, uint32_t cellMs, uint64_t nowMs);
    // A long split to tell: its most cells and how long it has been shown; once a split
    bool tell(int& cells, uint64_t& ms);

private:
    bool known_ = false;  // the screen's last cell and since when it stands there
    int lastX_ = 0, lastY_ = 0;
    uint64_t stillSince_ = 0;
    bool shown_ = false, told_ = false;  // the split shown now: since when, its most cells
    int most_ = 0;
    uint64_t since_ = 0, last_ = 0;
};

}  // namespace uagfx::serverspot
