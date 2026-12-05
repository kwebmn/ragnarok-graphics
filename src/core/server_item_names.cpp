#include "core/server_item_names.hpp"

#include <cctype>
#include <cstring>
#include <unordered_set>

namespace uagfx::serveritems {
namespace {

const Entry kEntries[] = {
#include "core/server_item_names_data.inc"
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

}  // namespace

const Entry* entries(size_t& count) {
    count = sizeof kEntries / sizeof kEntries[0];
    return kEntries;
}

Table tableOf(const char* path) {
    if (!path) return Table::None;
    if (endsWith(path, "idnum2itemdisplaynametable.txt")) return Table::Names;
    if (endsWith(path, "idnum2itemdesctable.txt")) return Table::Descriptions;
    return Table::None;
}

std::string completed(Table t, const std::string& text, size_t* added) {
    if (added) *added = 0;
    if (t == Table::None) return text;
    const std::string eol = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    const std::unordered_set<int> have = numbersIn(text);
    std::string more;
    size_t n = 0;
    for (const Entry& e : kEntries) {
        if (have.count(e.id)) continue;
        if (t == Table::Names) {
            more += std::to_string(e.id) + "#" + e.name + "#" + eol;
        } else {
            if (!*e.desc) continue;
            std::string lines(e.desc);
            std::string body;
            for (char c : lines) body += c == '\n' ? eol : std::string(1, c);
            more += std::to_string(e.id) + "#" + eol + body + eol + "#" + eol;
        }
        ++n;
    }
    if (added) *added = n;
    if (!n) return text;
    std::string out = text;
    if (!out.empty() && out.back() != '\n') out += eol;
    return out + more;
}

}  // namespace uagfx::serveritems
