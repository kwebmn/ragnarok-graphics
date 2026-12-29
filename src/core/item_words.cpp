#include "core/item_words.hpp"

#include <algorithm>

namespace uagfx::itemwords {

Book::Book(std::string text) : text_(std::move(text)) {
    for (size_t p = text_.find('\x1e'); p != std::string::npos; p = text_.find('\x1e', p + 1)) {
        int id = 0;
        size_t k = p + 1;
        for (; k < text_.size() && k < p + 7 && text_[k] >= '0' && text_[k] <= '9'; ++k)
            id = id * 10 + (text_[k] - '0');
        if (id > 0 && k < text_.size() && text_[k] == '\n') at_.emplace_back(id, uint32_t(k + 1));
    }
    std::sort(at_.begin(), at_.end());
}

bool Book::lines(int id, std::vector<std::string>& out) const {
    const auto it = std::lower_bound(at_.begin(), at_.end(), std::make_pair(id, uint32_t(0)));
    if (it == at_.end() || it->first != id) return false;
    const size_t stop = std::min(text_.find('\x1e', it->second), text_.size());
    std::vector<std::string> lines;
    for (size_t from = it->second; from < stop;) {
        const size_t end = std::min(text_.find('\n', from), stop);
        lines.push_back(text_.substr(from, end - from));
        from = end + 1;
    }
    if (lines.empty()) return false;
    out = std::move(lines);
    return true;
}

}  // namespace uagfx::itemwords
