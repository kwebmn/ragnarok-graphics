#include "core/voice_text.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <vector>

namespace uagfx::voicetext {
namespace {

// One code point from `s` at `i` (moved past it); a broken byte stands for itself
uint32_t next(const std::string& s, size_t& i) {
    const unsigned char b = static_cast<unsigned char>(s[i]);
    int more = b >= 0xF0 ? 3 : b >= 0xE0 ? 2 : b >= 0xC0 ? 1 : 0;
    if (more && i + size_t(more) >= s.size()) more = 0;  // cut short: the byte alone
    uint32_t c = more == 3 ? b & 0x07u : more == 2 ? b & 0x0Fu : more == 1 ? b & 0x1Fu : b;
    ++i;
    for (int k = 0; k < more && i < s.size(); ++k, ++i) c = (c << 6) | (static_cast<unsigned char>(s[i]) & 0x3Fu);
    return c;
}

void put(std::string& out, uint32_t c) {
    if (c < 0x80) {
        out += char(c);
    } else if (c < 0x800) {
        out += char(0xC0 | (c >> 6));
        out += char(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
        out += char(0xE0 | (c >> 12));
        out += char(0x80 | ((c >> 6) & 0x3F));
        out += char(0x80 | (c & 0x3F));
    } else {
        out += char(0xF0 | (c >> 18));
        out += char(0x80 | ((c >> 12) & 0x3F));
        out += char(0x80 | ((c >> 6) & 0x3F));
        out += char(0x80 | (c & 0x3F));
    }
}

uint32_t lower(uint32_t c) {
    if (c >= 'A' && c <= 'Z') return c + 32;
    if (c >= 0x410 && c <= 0x42F) return c + 0x20;  // А-Я
    if (c >= 0x400 && c <= 0x40F) return c + 0x50;  // Ё, Є, І, Ї...
    if (c == 0x490) return 0x491;                   // Ґ
    return c;
}

// A letter or a digit (the key keeps only these): ASCII's, Cyrillic, other letters past Latin-1's signs; not the
// punctuation and symbols' blocks (dashes, «…», «♪»)
bool wordy(uint32_t c) {
    if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) return true;
    if (c < 0xC0 || c == 0xD7 || c == 0xF7) return false;
    return !(c >= 0x2000 && c <= 0x2BFF) && !(c >= 0x3000 && c <= 0x303F) && !(c >= 0xFE00 && c <= 0xFFFF);
}

// Lower case, letters and digits only: what the made-up lines are compared by
std::string key(const std::string& s) {
    std::string k;
    for (size_t i = 0; i < s.size();) {
        const uint32_t c = next(s, i);
        if (wordy(c)) put(k, lower(c));
    }
    return k;
}

// Whisper's made-up lines (keys as key() makes them): its training's subtitle credits and video endings
const char* const kMadeUp[] = {
    "dimatorzok",
    "\xD1\x81\xD1\x83\xD0\xB1\xD1\x82\xD0\xB8\xD1\x82\xD1\x80",  // «субтитр» (-ы, -и: their credits)
    "\xD0\xBF\xD1\x80\xD0\xBE\xD0\xB4\xD0\xBE\xD0\xBB\xD0\xB6\xD0\xB5\xD0\xBD\xD0\xB8\xD0\xB5\xD1\x81\xD0\xBB\xD0\xB5"
    "\xD0\xB4\xD1\x83\xD0\xB5\xD1\x82",  // «продолжениеследует»
    "\xD1\x81\xD0\xBF\xD0\xB0\xD1\x81\xD0\xB8\xD0\xB1\xD0\xBE\xD0\xB7\xD0\xB0\xD0\xBF\xD1\x80\xD0\xBE\xD1\x81\xD0\xBC"
    "\xD0\xBE\xD1\x82\xD1\x80",  // «спасибозапросмотр»
    "\xD0\xB4\xD1\x8F\xD0\xBA\xD1\x83\xD1\x8E\xD0\xB7\xD0\xB0\xD0\xBF\xD0\xB5\xD1\x80\xD0\xB5\xD0\xB3\xD0\xBB\xD1\x8F"
    "\xD0\xB4",  // «дякуюзаперегляд»
    "\xD0\xBF\xD0\xBE\xD0\xB4\xD0\xBF\xD0\xB8\xD1\x81\xD1\x8B\xD0\xB2\xD0\xB0\xD0\xB9\xD1\x82\xD0\xB5\xD1\x81\xD1\x8C"
    "\xD0\xBD\xD0\xB0\xD0\xBA\xD0\xB0\xD0\xBD\xD0\xB0\xD0\xBB",  // «подписывайтесьнаканал»
    "\xD0\xBF\xD1\x96\xD0\xB4\xD0\xBF\xD0\xB8\xD1\x81\xD1\x83\xD0\xB9\xD1\x82\xD0\xB5\xD1\x81\xD1\x8C\xD0\xBD\xD0\xB0"
    "\xD0\xBA\xD0\xB0\xD0\xBD\xD0\xB0\xD0\xBB",  // «підписуйтесьнаканал»
    "\xD1\x81\xD0\xB8\xD0\xBD\xD0\xB5\xD1\x86\xD0\xBA\xD0\xB0\xD1\x8F",  // «синецкая» (a credits' editor)
    "thanksforwatching", "thankyouforwatching", "amaraorg", "pleasesubscribe",
};

// Brackets, stars, notes: what is between an opener and its closer is no speech
bool opener(uint32_t c, uint32_t& closer) {
    switch (c) {
    case '[': closer = ']'; return true;
    case '(': closer = ')'; return true;
    case '*': closer = '*'; return true;
    case 0x266A: case 0x266B: closer = c; return true;  // ♪ ♫
    default: return false;
    }
}

// The phrase's words; one of them most of a long phrase: Whisper looping on a sound
bool loops(const std::string& s) {
    std::vector<std::string> words;
    std::string w;
    for (size_t i = 0; i <= s.size(); ++i) {
        if (i == s.size() || s[i] == ' ') {
            const std::string k = key(w);
            if (!k.empty()) words.push_back(k);
            w.clear();
        } else {
            w += s[i];
        }
    }
    if (words.size() < 6) return false;
    std::map<std::string, size_t> count;
    size_t most = 0;
    for (const std::string& k : words) most = std::max(most, ++count[k]);
    return most * 4 >= words.size() * 3;
}

}  // namespace

std::string clean(const std::string& utf8) {
    std::string words;
    bool space = false;
    for (size_t i = 0; i < utf8.size();) {
        const size_t at = i;
        const uint32_t c = next(utf8, i);
        uint32_t closer = 0;
        if (opener(c, closer)) {
            size_t j = i;
            bool closed = false;
            while (j < utf8.size()) {
                const uint32_t d = next(utf8, j);
                if (d == closer || (closer == 0x266A && d == 0x266B) || (closer == 0x266B && d == 0x266A)) {
                    closed = true;
                    break;
                }
            }
            if (closed || closer == 0x266A || closer == 0x266B) {
                i = closed ? j : utf8.size();  // a lone note: the rest is its song
                space = !words.empty();
                continue;
            }
        }
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            space = !words.empty();
            continue;
        }
        if (space) words += ' ';
        space = false;
        words.append(utf8, at, i - at);
    }
    const std::string k = key(words);
    if (k.empty()) return std::string();
    for (const char* bad : kMadeUp)
        if (k.find(bad) != std::string::npos) return std::string();
    if (loops(words)) return std::string();
    return words;
}

}  // namespace uagfx::voicetext
