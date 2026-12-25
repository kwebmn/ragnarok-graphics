#pragma once
#include <cstdint>

namespace uagfx {

// 3.0.11-beta.51 (the concept): a cell's tip once the pointer has rested on it for 0.4 s - «Речі», the cart, the
// storage, the trade, the skill bar. 3.0.27-beta.67: one rule for them all
class HoverTip {
public:
    static constexpr uint64_t kMs = 400;
    // Each frame: the cell pointed at, -1 none; true - its tip shows
    bool frame(int cell, uint64_t now) {
        if (cell != cell_) {
            cell_ = cell;
            since_ = now;
            silent_ = false;
        }
        return cell >= 0 && !silent_ && now - since_ >= kMs;
    }
    // The card of `cell` was opened: its tip says the same over again, half under the card (the MCP check of .66) - none
    // till another cell is pointed at
    void opened(int cell) {
        cell_ = cell;
        silent_ = true;
    }

private:
    int cell_ = -1;
    uint64_t since_ = 0;
    bool silent_ = false;
};

}  // namespace uagfx
