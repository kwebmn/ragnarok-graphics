#include "core/settings/field.hpp"

#include <cctype>
#include <cstring>

namespace uagfx::settings {

int Field::valueAt(const char* p) const {
    switch (size_) {
        case 1: return kind_ == Kind::Flag ? int(*reinterpret_cast<const bool*>(p)) : int(uint8_t(*p));
        case 4: {
            int v = 0;
            std::memcpy(&v, p, 4);
            return v;
        }
        default: return 0;
    }
}

void Field::setAt(char* p, int v) const {
    if (kind_ == Kind::Flag) {
        *reinterpret_cast<bool*>(p) = v != 0;
    } else if (size_ == 1) {
        *p = char(v);
    } else if (size_ == 4) {
        std::memcpy(p, &v, 4);
    }
}

bool Field::same(const Config& a, const Config& b) const {
    switch (kind_) {
        case Kind::None: return true;
        case Kind::Word: return word(a) == word(b);
        case Kind::Own: return give(a) == give(b);
        default: return value(a) == value(b);
    }
}

void Field::copy(Config& to, const Config& from) const {
    switch (kind_) {
        case Kind::None: break;
        case Kind::Word: word(to) = word(from); break;
        case Kind::Own: {
            const std::string raw = give(from);
            std::string low = raw;
            for (char& ch : low) ch = char(std::tolower(static_cast<unsigned char>(ch)));
            take(to, low, raw);
            break;
        }
        default: set(to, value(from)); break;
    }
}

}  // namespace uagfx::settings
