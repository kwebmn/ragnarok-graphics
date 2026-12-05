#include "core/res_names.hpp"

#include "core/updates.hpp"

namespace uagfx::resnames {

void Table::parse(const std::string& text) {
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.compare(0, 2, "//") == 0) continue;
        const size_t first = line.find('#');
        if (first == 0 || first == std::string::npos) continue;
        const size_t second = line.find('#', first + 1);
        if (second == std::string::npos || second == first + 1) continue;
        names_[updates::lookupKey(line.substr(0, first))] = line.substr(first + 1, second - first - 1);
    }
}

std::string Table::real(const std::string& entry) const {
    if (names_.empty()) return {};
    const std::string key = updates::lookupKey(entry);
    static const std::string kData = "data\\", kTexture = "data\\texture\\";
    if (key.compare(0, kData.size(), kData) != 0) return {};
    auto it = names_.find(key.substr(kData.size()));
    if (it != names_.end()) return kData + it->second;
    if (key.compare(0, kTexture.size(), kTexture) == 0) {
        it = names_.find(key.substr(kTexture.size()));
        if (it != names_.end()) return kTexture + it->second;
    }
    return {};
}

}  // namespace uagfx::resnames
