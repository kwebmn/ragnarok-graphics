#pragma once
#include <cstddef>
#include <deque>
#include <functional>
#include <string>
#include <unordered_set>

namespace uagfx::iconqueue {

// 3.0.25-beta.28 (R-WVP27C «дуже довго почалось прогружати склад»: 123 icons over 12 s for 0.29 s of reading): the
// icons put off by the read budget (core/read_budget) kept in a queue, the oldest first, and read ahead a few a frame
// within that budget (win/client_tables pumpIcons) - not only when their window asks again: the item windows read
// their lists every 200-500 ms, so they came 1-2 at each such read
class Queue {
public:
    void put(const std::string& file);  // once while queued
    bool has(const std::string& file) const;
    size_t size() const;
    // While `allowed()`: the oldest taken out and `read` - how many were read
    int pump(const std::function<bool()>& allowed, const std::function<void(const std::string&)>& read);

private:
    std::deque<std::string> order_;
    std::unordered_set<std::string> in_;
};

}  // namespace uagfx::iconqueue
