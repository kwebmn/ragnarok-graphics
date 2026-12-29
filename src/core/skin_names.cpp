#include "core/skin_names.hpp"

namespace uagfx::skinnames {

Known Names::find(std::string_view skin, std::string_view name, const std::string*& path) {
    path = nullptr;
    if (skin != skin_) {
        names_.clear();
        skin_.assign(skin);
        return Known::No;
    }
    const auto it = names_.find(name);
    if (it == names_.end()) return Known::No;
    if (it->second.empty()) return Known::Absent;
    path = &it->second;
    return Known::Found;
}

void Names::keep(std::string_view name, std::string_view path) {
    if (names_.size() >= kMost || name.size() > kLongest || path.size() > kLongest) return;
    names_.emplace(std::string(name), std::string(path));
}

}  // namespace uagfx::skinnames
