#include "core/voice_pipe.hpp"

#include <cstdlib>

namespace uagfx::voicepipe {
namespace {

std::string oneLine(std::string s) {
    for (char& c : s)
        if (c == '\n' || c == '\r') c = ' ';
    return s;
}

// The line without its end; its first word and the rest after one space
std::string bare(const std::string& l) {
    size_t end = l.size();
    while (end > 0 && (l[end - 1] == '\n' || l[end - 1] == '\r')) --end;
    return l.substr(0, end);
}

std::string word(const std::string& l, size_t& at) {
    const size_t sp = l.find(' ', at);
    std::string w = l.substr(at, sp == std::string::npos ? std::string::npos : sp - at);
    at = sp == std::string::npos ? l.size() : sp + 1;
    return w;
}

bool number(const std::string& w, uint64_t& out, int base = 10) {
    if (w.empty() || w.size() > 20) return false;
    char* end = nullptr;
    out = std::strtoull(w.c_str(), &end, base);
    return end && *end == '\0';
}

}  // namespace

std::string line(const Message& m) {
    switch (m.kind) {
    case Kind::Ready: return "ready " + std::to_string(m.threads) + "\n";
    case Kind::Speech: return "speech\n";
    case Kind::Paused: return "paused\n";
    case Kind::Silent: return "silent\n";
    case Kind::Faded: return "faded\n";
    case Kind::Heard:
    case Kind::Dropped:
        return std::string(m.kind == Kind::Heard ? "heard " : "dropped ") + oneLine(m.language) + " " +
               std::to_string(m.ms) + " " + oneLine(m.text) + "\n";
    case Kind::Fail: {
        char code[16];
        snprintf(code, sizeof code, "%X", unsigned(m.code));
        return "fail " + oneLine(m.problem) + " " + code + " " + oneLine(m.text) + "\n";
    }
    case Kind::Got: return "got " + std::to_string(m.done) + " " + std::to_string(m.total) + "\n";
    case Kind::Done: return "done\n";
    case Kind::Log: return "log " + oneLine(m.text) + "\n";
    default: return "\n";
    }
}

bool parse(const std::string& raw, Message& m) {
    m = Message{};
    const std::string l = bare(raw);
    size_t at = 0;
    const std::string what = word(l, at);
    uint64_t a = 0, b = 0;
    if (what == "ready") {
        if (!number(word(l, at), a)) return false;
        m.kind = Kind::Ready;
        m.threads = int(a);
    } else if (what == "speech" || what == "paused" || what == "done" || what == "silent" || what == "faded") {
        m.kind = what == "speech"   ? Kind::Speech
                 : what == "paused" ? Kind::Paused
                 : what == "silent" ? Kind::Silent
                 : what == "faded"  ? Kind::Faded
                                    : Kind::Done;
    } else if (what == "heard" || what == "dropped") {
        m.language = word(l, at);
        if (m.language.empty() || !number(word(l, at), a)) return false;
        m.kind = what == "heard" ? Kind::Heard : Kind::Dropped;
        m.ms = int(a);
        m.text = l.substr(at);
    } else if (what == "fail") {
        m.problem = word(l, at);
        if (m.problem.empty() || !number(word(l, at), a, 16)) return false;
        m.kind = Kind::Fail;
        m.code = uint32_t(a);
        m.text = l.substr(at);
    } else if (what == "got") {
        if (!number(word(l, at), a) || !number(word(l, at), b)) return false;
        m.kind = Kind::Got;
        m.done = a;
        m.total = b;
    } else if (what == "log") {
        m.kind = Kind::Log;
        m.text = l.substr(at);
    } else {
        return false;
    }
    return true;
}

std::vector<std::string> lines(std::string& buffer) {
    std::vector<std::string> out;
    size_t at = 0;
    for (size_t nl; (nl = buffer.find('\n', at)) != std::string::npos; at = nl + 1)
        out.push_back(bare(buffer.substr(at, nl - at)));
    buffer.erase(0, at);
    return out;
}

std::string orderLine(OrderKind k, const std::string& value) {
    switch (k) {
    case OrderKind::Pause: return "pause\n";
    case OrderKind::Resume: return "resume\n";
    case OrderKind::Language: return "language " + oneLine(value) + "\n";
    default: return "quit\n";
    }
}

bool parseOrder(const std::string& raw, Order& o) {
    o = Order{};
    const std::string l = bare(raw);
    size_t at = 0;
    const std::string what = word(l, at);
    if (what == "pause") o.kind = OrderKind::Pause;
    else if (what == "resume") o.kind = OrderKind::Resume;
    else if (what == "quit") o.kind = OrderKind::Quit;
    else if (what == "language") {
        o.kind = OrderKind::Language;
        o.value = l.substr(at);
        return !o.value.empty();
    } else {
        return false;
    }
    return true;
}

}  // namespace uagfx::voicepipe
