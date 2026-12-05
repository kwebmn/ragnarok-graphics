#include "core/login_mark.hpp"

namespace uagfx::loginmark {

int langIndex(settings::Lang l) {
    switch (l) {
        case settings::Lang::En: return 1;
        case settings::Lang::Uk: return 2;
        case settings::Lang::Ru: return 3;
    }
    return 0;
}

uint16_t versionWord(const char* version) {
    if (!version) return 0;
    int parts[3] = {0, 0, 0};
    int at = 0;
    bool digit = false;
    for (const char* c = version; *c && *c != '-'; ++c) {
        if (*c >= '0' && *c <= '9') {
            parts[at] = parts[at] * 10 + (*c - '0');
            if (parts[at] > 999) return 0;
            digit = true;
        } else if (*c == '.' && digit && at < 2) {
            ++at;
            digit = false;
        } else {
            return 0;
        }
    }
    if (at != 2 || !digit || parts[1] > 9 || parts[2] > 99) return 0;
    const int word = parts[0] * 1000 + parts[1] * 100 + parts[2];
    return word > 0xFFFF ? 0 : uint16_t(word);
}

bool mark(uint8_t* p, size_t n, int lang, uint16_t version) {
    if (!p || n < kLoginSize || p[0] != 0x9b || p[1] != 0x00) return false;
    p[2] = uint8_t(version & 0xFF);
    p[3] = uint8_t(version >> 8);
    p[13] = 'U';
    p[14] = 'A';
    p[15] = 'G';
    p[16] = 0;
    if (lang >= 1 && lang <= 250) {
        p[8] = uint8_t(lang);
        p[16] = kLangBit;
    }
    return true;
}

}  // namespace uagfx::loginmark
