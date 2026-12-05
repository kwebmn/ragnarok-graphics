#include "core/mob_looks.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>

namespace uagfx::moblooks {
namespace {

struct Pair {
    uint16_t real, look;
};
const Pair kPairs[] = {
#include "core/mob_looks_data.inc"
};

std::string folded(const std::string& s) {  // trimmed, ASCII lower case: the server's and the reference's spellings
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    std::string out = s.substr(a, b - a);
    for (char& c : out) c = char(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

const Pair* firstOf(int look) {
    const Pair* const end = kPairs + sizeof kPairs / sizeof kPairs[0];
    const Pair* p = std::lower_bound(kPairs, end, look, [](const Pair& x, int v) { return x.look < v; });
    return p != end && p->look == look ? p : nullptr;
}

}  // namespace

bool isLook(int cls) { return cls > 0 && cls <= 0xFFFF && firstOf(cls) != nullptr; }

int realOf(int cls, const std::string& name, const std::function<std::string(int)>& nameOf) {
    const Pair* p = isLook(cls) ? firstOf(cls) : nullptr;
    const std::string want = folded(name);
    if (!p || want.empty() || !nameOf) return cls;
    if (folded(nameOf(cls)) == want) return cls;  // the look-alike itself
    const Pair* const end = kPairs + sizeof kPairs / sizeof kPairs[0];
    for (; p != end && p->look == cls; ++p)
        if (folded(nameOf(p->real)) == want) return p->real;
    return cls;
}

}  // namespace uagfx::moblooks
