#include "core/icon_queue.hpp"

namespace uagfx::iconqueue {

void Queue::put(const std::string& file) {
    if (in_.insert(file).second) order_.push_back(file);
}

bool Queue::has(const std::string& file) const { return in_.count(file) > 0; }

size_t Queue::size() const { return order_.size(); }

int Queue::pump(const std::function<bool()>& allowed, const std::function<void(const std::string&)>& read) {
    int n = 0;
    while (!order_.empty() && allowed()) {
        const std::string file = std::move(order_.front());
        order_.pop_front();
        in_.erase(file);
        read(file);
        ++n;
    }
    return n;
}

}  // namespace uagfx::iconqueue
