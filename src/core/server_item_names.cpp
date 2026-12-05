#include "core/server_item_names.hpp"

#include <cctype>
#include <cstring>
#include <unordered_set>

namespace uagfx::serveritems {
namespace {

const Entry kEntries[] = {
#include "core/server_item_names_data.inc"
};

const Look kLooks[] = {  // 3.0.24-beta.145
#include "core/server_item_looks_data.inc"
};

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

}  // namespace

const Entry* entries(size_t& count) {
    count = sizeof kEntries / sizeof kEntries[0];
    return kEntries;
}

const Look* looks(size_t& count) {
    count = sizeof kLooks / sizeof kLooks[0];
    return kLooks;
}

Table tableOf(const char* path) {
    if (!path) return Table::None;
    if (endsWith(path, "idnum2itemdisplaynametable.txt")) return Table::Names;
    if (endsWith(path, "idnum2itemdesctable.txt")) return Table::Descriptions;
    // 3.0.24-beta.145: the pictures' and the unidentified names' (a name whole: "num2..." never ends "idnum2...")
    if (endsWith(path, "idnum2itemresnametable.txt")) return Table::Pictures;
    if (endsWith(path, "num2itemresnametable.txt")) return Table::UnidentifiedPictures;
    if (endsWith(path, "num2itemdisplaynametable.txt")) return Table::UnidentifiedNames;
    return Table::None;
}

std::string completed(Table t, const std::string& text, size_t* added) {
    if (added) *added = 0;
    if (t == Table::None) return text;
    const std::string eol = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    const std::unordered_set<int> have = numbersIn(text);
    std::string more;
    size_t n = 0;
    if (t == Table::Pictures || t == Table::UnidentifiedPictures || t == Table::UnidentifiedNames) {
        for (const Look& l : kLooks) {  // 3.0.24-beta.145: the looks the client has
            const char* v = t == Table::Pictures               ? l.picture
                            : t == Table::UnidentifiedPictures ? l.unpicture
                                                               : l.unname;
            if (have.count(l.id) || !*v) continue;
            more += std::to_string(l.id) + "#" + v + "#" + eol;
            ++n;
        }
    }
    if (t == Table::Names || t == Table::Descriptions) {
        for (const Entry& e : kEntries) {
            if (have.count(e.id)) continue;
            if (t == Table::Names) {
                const std::string name = tableName(e.name);  // 3.0.24-beta.142
                if (name.empty()) continue;
                more += std::to_string(e.id) + "#" + name + "#" + eol;
            } else {
                if (!*e.desc) continue;
                const std::string desc(e.desc);
                std::string body;
                for (size_t at = 0;;) {
                    const size_t end = desc.find('\n', at);
                    body += tableLine(desc.substr(at, end == std::string::npos ? std::string::npos : end - at));
                    if (end == std::string::npos) break;
                    body += eol;
                    at = end + 1;
                }
                more += std::to_string(e.id) + "#" + eol + body + eol + "#" + eol;
            }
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
