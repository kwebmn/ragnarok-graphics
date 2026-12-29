#include "core/item_desc.hpp"

#include <cctype>
#include <cstring>

namespace uagfx::itemdesc {
namespace {

bool hexAt(const std::string& s, size_t at) {
    if (at + 7 > s.size() || s[at] != '^') return false;
    for (size_t k = 1; k <= 6; ++k)
        if (!std::isxdigit(static_cast<unsigned char>(s[at + k]))) return false;
    return true;
}

// The words without their colour marks, the line breaks as spaces, the spaces one at a time, trimmed
std::string clean(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size();) {
        if (hexAt(s, i)) {
            i += 7;
            continue;
        }
        const char ch = s[i] == '\n' || s[i] == '\r' || s[i] == '\t' ? ' ' : s[i];
        if (!(ch == ' ' && (out.empty() || out.back() == ' '))) out += ch;
        ++i;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

bool sameColour(const std::string& s, size_t at, const char* rgb) {  // «^777777», any case
    if (!hexAt(s, at)) return false;
    for (size_t k = 0; k < 6; ++k)
        if (std::tolower(static_cast<unsigned char>(s[at + 1 + k])) != rgb[k]) return false;
    return true;
}

// 3.0.28-beta.31: a letter of the words - a Latin one, or any byte of another alphabet's (UTF-8: the descriptions in
// the interface's language, core/item_words)
bool letter(char c) { return std::isalpha(static_cast<unsigned char>(c)) || (static_cast<unsigned char>(c) & 0x80); }

size_t lettersIn(const std::string& s, size_t from, size_t to) {
    size_t n = 0;
    for (size_t k = from; k < to; ++k) n += (static_cast<unsigned char>(s[k]) & 0xC0) != 0x80;
    return n;
}

bool cyrillicLead(unsigned char c) { return c >= 0xD0 && c <= 0xD2; }

// a small Cyrillic letter there: а-п D0 B0-BF, р-я and ё, є, і, ї D1 80-9F, ґ D2 91
bool smallCyrillic(const std::string& s) {
    if (s.size() < 2) return false;
    const unsigned char a = static_cast<unsigned char>(s[0]), b = static_cast<unsigned char>(s[1]);
    return (a == 0xD0 && b >= 0xB0) || (a == 0xD1 && b <= 0x9F) || (a == 0xD2 && b == 0x91);
}

// A line «Key: value» from `at` (a line's start): its key's end and where its value starts; false none
bool keyAt(const std::string& s, size_t at, size_t& keyFrom, size_t& keyTo, size_t& valueFrom) {
    size_t i = at;
    while (i < s.size() && (s[i] == ' ' || hexAt(s, i))) i += s[i] == ' ' ? 1 : 7;  // a colour before it
    if (i >= s.size() || !letter(s[i])) return false;
    keyFrom = i;
    while (i < s.size() && i - keyFrom < 64 && (letter(s[i]) || s[i] == ' ' || s[i] == '.')) ++i;
    if (lettersIn(s, keyFrom, i) > 32) return false;
    if (i >= s.size() || s[i] != ':') return false;
    keyTo = i;
    while (keyTo > keyFrom && s[keyTo - 1] == ' ') --keyTo;
    ++i;
    while (i < s.size() && s[i] == ' ') ++i;
    valueFrom = i;
    return keyTo > keyFrom;
}

// 3.0.27-beta.65: where a known fact with a value of its own colour stands after the line's words («warmth in cold
// weather. Item Class: ^777777Armor»); `end` - none, or the line begins with one
size_t factAfterWords(const std::string& s, size_t at, size_t end) {
    size_t from = 0, to = 0, value = 0;
    const auto known = [&](size_t p) {
        return keyAt(s, p, from, to, value) && sameColour(s, value, "777777") &&
               keyOf(s.substr(from, to - from)) != Key::Unknown;
    };
    if (known(at)) return end;
    for (size_t p = s.find(' ', at); p < end; p = s.find(' ', p + 1))
        if (known(p) && from == p + 1) return from;
    return end;
}

// Whether a line's words go on in the next: the next starts small, or this one - cut by the table's width (20 letters
// or more) - ends in a word (not in a full stop, a colon, a figure, a «%»: an effect's line, «VIT +1» over «Max HP
// +100»); a set's things one under the other («Bison Set», «Thorny Buckler») stay apart
bool goesOn(const std::string& line, const std::string& next) {
    if (line.empty() || next.empty()) return false;
    if (std::islower(static_cast<unsigned char>(next[0])) || smallCyrillic(next)) return true;
    const unsigned char last = static_cast<unsigned char>(line.back());
    if (lettersIn(line, 0, line.size()) < 20 || std::strchr(".!?:%+)", last) || std::isdigit(last)) return false;
    if ((last & 0x80) && line.size() > 1 && cyrillicLead(static_cast<unsigned char>(line[line.size() - 2])))
        return true;
    return std::isalpha(last) || last == ',' || last == '-';
}

}  // namespace

Read read(const std::vector<std::string>& lines) {
    Read r;
    std::string all;
    for (size_t k = 0; k < lines.size(); ++k) all += (k ? "\n" : "") + lines[k];
    std::vector<std::string> words;  // the lines of words in order, "" a gap (a fact, an empty line, a white «_»)
    size_t at = 0;
    while (at <= all.size()) {
        size_t end = all.find('\n', at);
        if (end == std::string::npos) end = all.size();
        size_t keyFrom = 0, keyTo = 0, valueFrom = 0;
        if (const size_t fact = factAfterWords(all, at, end); fact < end) {
            words.push_back(clean(all.substr(at, fact - at)));
            at = fact;
        }
        if (keyAt(all, at, keyFrom, keyTo, valueFrom) && valueFrom < all.size()) {
            const std::string key = all.substr(keyFrom, keyTo - keyFrom);
            if (sameColour(all, valueFrom, "777777")) {  // a value of its own colour - to its end, over lines
                size_t stop = valueFrom + 7;
                while (stop < all.size() && !sameColour(all, stop, "000000")) ++stop;
                r.facts.push_back(Fact{key, clean(all.substr(valueFrom, stop - valueFrom))});
                words.emplace_back();
                const size_t after = stop < all.size() ? stop + 7 : stop;
                size_t lineEnd = all.find('\n', after);
                if (lineEnd == std::string::npos) lineEnd = all.size();
                // the rest of its line: another fact («Weapon Class : … Attack Strength : …»), else words
                at = clean(all.substr(after, lineEnd - after)).empty() ? lineEnd + 1 : after;
                continue;
            }
            const std::string value = clean(all.substr(valueFrom, end > valueFrom ? end - valueFrom : 0));
            if (keyOf(key) != Key::Unknown && !value.empty() && value.size() < 60) {  // a known key, plain
                r.facts.push_back(Fact{key, value});
                words.emplace_back();
                at = end + 1;
                continue;
            }
        }
        std::string line = clean(all.substr(at, end - at));
        if (line == "_") line.clear();
        words.push_back(line);
        at = end + 1;
    }
    std::string paragraph;
    for (size_t k = 0; k < words.size(); ++k) {
        if (words[k].empty()) {
            if (!paragraph.empty()) r.paragraphs.push_back(paragraph);
            paragraph.clear();
            continue;
        }
        paragraph += (paragraph.empty() ? "" : " ") + words[k];
        if (k + 1 < words.size() && goesOn(words[k], words[k + 1])) continue;
        r.paragraphs.push_back(paragraph);
        paragraph.clear();
    }
    if (!paragraph.empty()) r.paragraphs.push_back(paragraph);
    return r;
}

const std::vector<Name>& names() {
    static const std::vector<Name> kNames = {
        {"weight", Key::Weight},
        {"class", Key::Class},                  {"item class", Key::Class},
        {"weapon class", Key::Class},           {"weapon item class", Key::Class},
        {"type", Key::Class},                   {"weapon type", Key::Class},
        {"item type", Key::Class},
        {"attack", Key::Attack},                {"attack strength", Key::Attack},
        {"atk", Key::Attack},                   {"power", Key::Attack},
        {"damage", Key::Attack},
        {"defense", Key::Defense},              {"defense rate", Key::Defense},
        {"defence", Key::Defense},              {"defence rate", Key::Defense},
        {"def", Key::Defense},
        {"weapon level", Key::WeaponLevel},     {"weapon lv", Key::WeaponLevel},
        {"weapon lvl", Key::WeaponLevel},
        {"required level", Key::RequiredLevel}, {"required lv", Key::RequiredLevel},
        {"required lvl", Key::RequiredLevel},   {"level requirement", Key::RequiredLevel},
        {"lvl required", Key::RequiredLevel},   {"req level", Key::RequiredLevel},
        {"requirement", Key::RequiredLevel},
        {"job", Key::Jobs},                     {"jobs", Key::Jobs},
        {"applicable job", Key::Jobs},          {"applicable jobs", Key::Jobs},
        {"available job", Key::Jobs},           {"available jobs", Key::Jobs},
        {"location", Key::Location},            {"position", Key::Location},
        {"head position", Key::Location},       {"head slot", Key::Location},
        {"item position", Key::Location},       {"equip", Key::Location},
        {"equipped on", Key::Location},
        {"slot", Key::Slots},                   {"slots", Key::Slots},
        {"property", Key::Element},             {"element", Key::Element},
        {"compound on", Key::CompoundOn},
    };
    return kNames;
}

// 3.0.28-beta.31: the same in the Russian and the Ukrainian words, as they stand there (the card's own labels, names()
// above, leave those as they are)
Key translatedKeyOf(const std::string& key) {
    static const std::vector<Name> kNames = {
        {"Вес", Key::Weight},                  {"Вага", Key::Weight},
        {"Тип", Key::Class},                   {"Тип оружия", Key::Class},
        {"Класс", Key::Class},                 {"Класс предмета", Key::Class},
        {"Класс оружия", Key::Class},          {"Класс оружейного предмета", Key::Class},
        {"Тип зброї", Key::Class},             {"Клас", Key::Class},
        {"Клас предмета", Key::Class},         {"Клас зброї", Key::Class},
        {"Сила атаки", Key::Attack},           {"Урон", Key::Attack},
        {"Шкода", Key::Attack},                {"Защита", Key::Defense},
        {"Захист", Key::Defense},              {"Показник захисту", Key::Defense},
        {"Уровень оружия", Key::WeaponLevel},  {"Рівень зброї", Key::WeaponLevel},
        {"Требуемый уровень", Key::RequiredLevel}, {"Потрібний рівень", Key::RequiredLevel},
        {"Профессии", Key::Jobs},              {"Профессия", Key::Jobs},
        {"Доступные классы", Key::Jobs},       {"Доступные профессии", Key::Jobs},
        {"Подходит классам", Key::Jobs},       {"Професії", Key::Jobs},
        {"Професія", Key::Jobs},               {"Доступні професії", Key::Jobs},
        {"Доступно професіям", Key::Jobs},     {"Место", Key::Location},
        {"Позиция", Key::Location},            {"Слот головы", Key::Location},
        {"Слот на голове", Key::Location},     {"Місце", Key::Location},
        {"Позиція", Key::Location},            {"Слот голови", Key::Location},
        {"Свойство", Key::Element},            {"Властивість", Key::Element},
    };
    for (const Name& n : kNames)
        if (key == n.words) return n.key;
    return Key::Unknown;
}

Key keyOf(const std::string& key) {
    std::string k;
    for (const char ch : key) {
        const char low = char(std::tolower(static_cast<unsigned char>(ch)));
        if (low == '.') continue;
        if (!(low == ' ' && (k.empty() || k.back() == ' '))) k += low;
    }
    while (!k.empty() && k.back() == ' ') k.pop_back();
    for (const Name& n : names())
        if (k == n.words) return n.key;
    return translatedKeyOf(key);
}

}  // namespace uagfx::itemdesc
