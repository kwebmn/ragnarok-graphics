#include "core/log_files.hpp"

namespace uagfx::logfiles {
namespace {

// Where a name's ".log" starts; npos for a name without one
size_t logDot(const std::string& path) {
    const size_t slash = path.find_last_of('\\');
    const size_t dot = path.find_last_of('.');
    const bool log = dot != std::string::npos && (slash == std::string::npos || dot > slash) &&
                     path.compare(dot, std::string::npos, ".log") == 0;
    return log ? dot : std::string::npos;
}

// The name with a word before its ".log" ("a.log" -> "a.<word>.log"); a name without one gets ".<word>" at the end.
std::string withWord(const std::string& path, const char* word) {
    const size_t dot = logDot(path);
    return dot != std::string::npos ? path.substr(0, dot) + "." + word + ".log" : path + "." + word;
}

}  // namespace

std::string slotted(const std::string& path, int slot) {
    if (slot <= 1) return path;
    const std::string tail = "-" + std::to_string(slot);
    const size_t dot = logDot(path);
    return dot != std::string::npos ? path.substr(0, dot) + tail + ".log" : path + tail;
}

std::string previous(const std::string& path) { return withWord(path, "prev"); }

std::string part(const std::string& path) { return withWord(path, "1"); }

std::string firstLine(const std::string& log) {
    const size_t end = log.find_first_of("\r\n");
    return log.substr(0, end == std::string::npos ? log.size() : end);
}

Which whichLog(const std::string& start, const std::string& now, const std::string& nowPart,
               const std::string& prev) {
    if (start.empty()) return Which::Now;  // not known at the start: as before
    if (firstLine(now) == start || firstLine(nowPart) == start) return Which::Now;
    return firstLine(prev) == start ? Which::Previous : Which::None;
}

unsigned long processOf(const std::string& line) {
    static const std::string kWord = "(process ";
    const size_t at = line.rfind(kWord);  // the last: the folder's name may hold one
    if (at == std::string::npos) return 0;
    unsigned long n = 0;
    size_t i = at + kWord.size();
    for (; i < line.size() && line[i] >= '0' && line[i] <= '9'; ++i)
        n = n * 10 + static_cast<unsigned long>(line[i] - '0');
    return i < line.size() && line[i] == ')' ? n : 0;
}

Which whichLog(unsigned long process, const std::string& start, const std::string& now, const std::string& nowPart,
               const std::string& prev) {
    const unsigned long current = processOf(firstLine(now)), aside = processOf(firstLine(nowPart));
    const unsigned long before = processOf(firstLine(prev));
    if (process && (current == process || aside == process)) return Which::Now;
    if (process && before == process) return Which::Previous;
    // another process's log: not the watched game's, whatever line was noted at the start
    return current || aside ? Which::None : whichLog(start, now, nowPart, prev);
}

std::string folderOf(const std::string& path) {
    const size_t slash = path.find_last_of('\\');
    return slash == std::string::npos ? std::string() : path.substr(0, slash);
}

int secondsAt(const std::string& log, size_t at) {
    const size_t line = at == 0 ? 0 : log.rfind('\n', at - 1) + 1;  // npos + 1: the first line
    if (line + 8 > log.size()) return -1;
    const char* p = log.data() + line;
    const auto digits = [&](int i) { return p[i] >= '0' && p[i] <= '9' && p[i + 1] >= '0' && p[i + 1] <= '9'; };
    if (!digits(0) || p[2] != ':' || !digits(3) || p[5] != ':' || !digits(6)) return -1;
    const auto two = [&](int i) { return (p[i] - '0') * 10 + (p[i + 1] - '0'); };
    return two(0) * 3600 + two(3) * 60 + two(6);
}

}  // namespace uagfx::logfiles
