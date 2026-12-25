#include "core/server_item_names.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <unordered_set>

#include "core/item_texts.hpp"

namespace uagfx::serveritems {
namespace {

const Entry kEntries[] = {
#include "core/server_item_names_data.inc"
};

const Look kLooks[] = {  // 3.0.24-beta.145
#include "core/server_item_looks_data.inc"
};

const Illustration kIllustrations[] = {  // 3.0.24-beta.147
#include "core/server_card_illusts_data.inc"
};

// the game's folders, CP949: 유저인터페이스 (the interface's pictures), 아이템 (the items' sprites)
const char* const kUi = "\xc0\xaf\xc0\xfa\xc0\xce\xc5\xcd\xc6\xe4\xc0\xcc\xbd\xba";
const char* const kItemSprites = "\xbe\xc6\xc0\xcc\xc5\xdb";

// 3.0.24-beta.147: a picture the game can show - its icon and its sprite on the ground
bool pictureThere(const std::string& picture, const Has& has) {
    return has(std::string("data\\texture\\") + kUi + "\\item\\" + picture + ".bmp") &&
           has(std::string("data\\sprite\\") + kItemSprites + "\\" + picture + ".spr") &&
           has(std::string("data\\sprite\\") + kItemSprites + "\\" + picture + ".act");
}

bool endsWith(const char* path, const char* tail) {
    const size_t n = std::strlen(path), m = std::strlen(tail);
    if (n < m) return false;
    for (size_t i = 0; i < m; ++i)
        if (std::tolower(static_cast<unsigned char>(path[n - m + i])) != tail[i]) return false;
    return n == m || path[n - m - 1] == '\\' || path[n - m - 1] == '/';
}

// every number the table names: a line that starts with digits and a '#'
std::unordered_set<int> numbersIn(const std::string& text) {
    std::unordered_set<int> out;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        size_t k = at;
        int n = 0;
        while (k < end && std::isdigit(static_cast<unsigned char>(text[k])) && n < 10000000)
            n = n * 10 + (text[k++] - '0');
        if (k > at && k < end && text[k] == '#') out.insert(n);
        at = end + 1;
    }
    return out;
}

// 3.0.24-beta.142 (5.12: .137-.141 died at the game's start, «не запускается новая версия»): the game splits its
// tables at '#' and takes the names' tokens in pairs, number and name, until it meets the list's end exactly (uaRO.exe
// FUN_00500420); one '#' in the server's 32404 «Engine_pile_bunker____#_!todo_check_english_name» made the count odd
// and the game read past its list. A name ends before its '#' (the server's note after it), with no '_' at its end;
// a "//" start (a note to the game) cut; nothing left - no line
std::string tableName(const char* raw) {
    std::string s(raw);
    s = s.substr(0, s.find('#'));
    for (char& c : s)
        if (c == '\r' || c == '\n') c = '_';
    while (!s.empty() && s.back() == '_') s.pop_back();
    while (s.compare(0, 2, "//") == 0) s.erase(0, 1);
    return s;
}

// A description's line as the game reads it: no '#' (it splits the line), not digits alone or a "//" start (the game
// takes those for an item's number or a note)
std::string tableLine(std::string s) {
    for (char& c : s)
        if (c == '#' || c == '\r') c = ' ';
    if (s.compare(0, 2, "//") == 0 || (!s.empty() && s.find_first_not_of("0123456789") == std::string::npos))
        s.insert(0, " ");
    return s;
}

// an item's words as the table has them: its lines, the table's own line ends between
std::string tableWords(const char* words, const std::string& eol) {
    const std::string all(words);
    std::string out;
    for (size_t at = 0;;) {
        const size_t end = all.find('\n', at);
        out += tableLine(all.substr(at, end == std::string::npos ? std::string::npos : end - at));
        if (end == std::string::npos) return out;
        out += eol;
        at = end + 1;
    }
}

// 3.0.27-beta.65 (R-PSGMNH: Sleipnir's weight 350, the server's 35): the table's own words known to be wrong give way
// to the server's (core/item_texts), an item it has nothing of gets a block; `added`, `righted` how many
std::string withDescriptions(const itemtexts::Lists& lists, const std::string& text, const std::string& eol,
                             size_t& added, size_t& righted) {
    std::unordered_set<int> have;
    std::string out;
    size_t at = 0;
    for (const itemtexts::Block& b : itemtexts::blocksOf(text)) {
        have.insert(b.id);
        if (b.lines.empty() || !lists.wrong(b.id, itemtexts::markOf(b.lines))) continue;
        const char* const words = lists.wordsOf(b.id);
        if (!words) continue;
        out.append(text, at, size_t(b.lines.front().data() - text.data()) - at);
        out += tableWords(words, eol);
        at = size_t(b.lines.back().data() + b.lines.back().size() - text.data());
        ++righted;
    }
    out.append(text, at, std::string::npos);
    std::string more;
    for (size_t k = 0; k < lists.textCount; ++k) {
        const itemtexts::Text& t = lists.texts[k];
        if (have.count(t.id)) continue;
        more += std::to_string(t.id) + "#" + eol + tableWords(t.words, eol) + eol + "#" + eol;
        ++added;
    }
    if (added && !out.empty() && out.back() != '\n') out += eol;
    return out + more;
}

// itemslotcounttable.txt («1115#3#» a line): a count known to be wrong the server's, an item it has none of a line
std::string withSlotCounts(const std::string& text, const std::string& eol, size_t& added, size_t& righted) {
    std::unordered_set<int> have;
    std::string out;
    size_t at = 0;
    for (size_t line = 0; line < text.size();) {
        const size_t end = std::min(text.find('\n', line), text.size());
        const size_t mark = text.find('#', line);
        const size_t close = mark < end ? text.find('#', mark + 1) : end;
        const bool number = mark < end && mark > line &&
                            text.find_first_not_of("0123456789", line) == mark && close < end;
        if (number) {
            const int id = int(std::strtol(text.c_str() + line, nullptr, 10));
            have.insert(id);
            const itemtexts::Slots* const s = itemtexts::slotsOf(id);
            if (s && s->was >= 0 && text.compare(mark + 1, close - mark - 1, std::to_string(s->was)) == 0) {
                out.append(text, at, mark + 1 - at);
                out += std::to_string(s->slots);
                at = close;
                ++righted;
            }
        }
        line = end + 1;
    }
    out.append(text, at, std::string::npos);
    std::string more;
    size_t count = 0;
    const itemtexts::Slots* const all = itemtexts::slotCounts(count);
    for (size_t k = 0; k < count; ++k) {
        if (have.count(all[k].id) || !all[k].slots) continue;
        more += std::to_string(all[k].id) + "#" + std::to_string(all[k].slots) + "#" + eol;
        ++added;
    }
    if (added && !out.empty() && out.back() != '\n') out += eol;
    return out + more;
}

}  // namespace

const Entry* entries(size_t& count) {
    count = sizeof kEntries / sizeof kEntries[0];
    return kEntries;
}

const Look* looks(size_t& count) {
    count = sizeof kLooks / sizeof kLooks[0];
    return kLooks;
}

const Illustration* illustrations(size_t& count) {
    count = sizeof kIllustrations / sizeof kIllustrations[0];
    return kIllustrations;
}

Table tableOf(const char* path) {
    if (!path) return Table::None;
    if (endsWith(path, "idnum2itemdisplaynametable.txt")) return Table::Names;
    if (endsWith(path, "idnum2itemdesctable.txt")) return Table::Descriptions;
    // 3.0.24-beta.145: the pictures' and the unidentified names' (a name whole: "num2..." never ends "idnum2...")
    if (endsWith(path, "idnum2itemresnametable.txt")) return Table::Pictures;
    if (endsWith(path, "num2itemresnametable.txt")) return Table::UnidentifiedPictures;
    if (endsWith(path, "num2itemdisplaynametable.txt")) return Table::UnidentifiedNames;
    if (endsWith(path, "num2cardillustnametable.txt")) return Table::CardIllustrations;  // 3.0.24-beta.147
    if (endsWith(path, "num2itemdesctable.txt")) return Table::UnidentifiedDescriptions;  // 3.0.24-beta.149
    if (endsWith(path, "itemslotcounttable.txt")) return Table::SlotCounts;
    return Table::None;
}

std::string completed(Table t, const std::string& text, size_t* added, const Has& has, size_t* missing,
                      size_t* righted) {
    if (added) *added = 0;
    if (missing) *missing = 0;
    if (righted) *righted = 0;
    if (t == Table::None) return text;
    const std::string eol = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    if (t == Table::Descriptions || t == Table::UnidentifiedDescriptions || t == Table::SlotCounts) {
        size_t more = 0, right = 0;
        std::string out = t == Table::SlotCounts ? withSlotCounts(text, eol, more, right)
                                                 : withDescriptions(t == Table::Descriptions
                                                                        ? itemtexts::described()
                                                                        : itemtexts::unidentified(),
                                                                    text, eol, more, right);
        if (added) *added = more;
        if (righted) *righted = right;
        return out;
    }
    const std::unordered_set<int> have = numbersIn(text);
    std::string more;
    size_t n = 0, gone = 0;
    std::unordered_map<std::string, bool> there;  // 3.0.24-beta.147: a picture asked once (the cards' one 596 times)
    const auto pictured = [&](const char* picture) {
        const auto it = there.find(picture);
        return it != there.end() ? it->second : (there[picture] = pictureThere(picture, has));
    };
    if (t == Table::Pictures || t == Table::UnidentifiedPictures || t == Table::UnidentifiedNames) {
        for (const Look& l : kLooks) {  // 3.0.24-beta.145: the looks the client has
            const char* v = t == Table::Pictures               ? l.picture
                            : t == Table::UnidentifiedPictures ? l.unpicture
                                                               : l.unname;
            if (have.count(l.id) || !*v) continue;
            // 3.0.24-beta.147: a picture where its files are (asked), else the HD client's own alone
            const uint8_t bit = t == Table::Pictures ? 1 : 2;
            if (t != Table::UnidentifiedNames && (has ? !pictured(v) : !(l.known & bit))) {
                ++gone;
                continue;
            }
            more += std::to_string(l.id) + "#" + v + "#" + eol;
            ++n;
        }
    }
    if (t == Table::CardIllustrations) {  // 3.0.24-beta.147: the builder's list, each where the game has its picture
        for (const Illustration& i : kIllustrations) {
            if (have.count(i.id)) continue;
            if (!has || !has(std::string("data\\texture\\") + kUi + "\\cardbmp\\" + i.name + ".bmp")) {
                ++gone;
                continue;
            }
            more += std::to_string(i.id) + "#" + i.name + "#" + eol;
            ++n;
        }
    }
    if (missing) *missing = gone;
    if (t == Table::Names) {
        for (const Entry& e : kEntries) {
            const std::string name = have.count(e.id) ? std::string() : tableName(e.name);  // 3.0.24-beta.142
            if (name.empty()) continue;
            more += std::to_string(e.id) + "#" + name + "#" + eol;
            ++n;
        }
    }
    if (added) *added = n;
    if (!n) return text;
    std::string out = text;
    if (!out.empty() && out.back() != '\n') out += eol;
    return out + more;
}

}  // namespace uagfx::serveritems
