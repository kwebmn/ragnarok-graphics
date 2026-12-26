#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

// 3.0.27-beta.71 (F174: NVIDIA's own start of DLSS in the background takes 8 s on some PCs, under 2 on others, and the
// first map of a quick login waits for its end): where a thread spends its time, by looks at its stack again and
// again (host/start_looks) - each told by what was asked of Windows and who asked («WinVerifyTrust from
// sl.interposer.dll») and by the function the thread stood in. The stack's words hold a few stale calls
// (core/stack_scan): the shares of all the looks tell, not one of them
namespace uagfx::threadlooks {

struct Call {
    std::string module, function;  // the function "": the place has no name
};

bool maker(const std::string& module);  // not Windows' own: NVIDIA's (Streamline, NGX, the driver) or ours
// The words of a look: its calls from the place the thread stands at outwards, the newest first
std::string asked(const std::vector<Call>& calls);

class Tally {
public:
    void add(const std::vector<Call>& calls, uint64_t ms);  // a look, the time since the one before it
    size_t looks() const { return looks_; }
    std::string askedMost(size_t most) const;  // "WinVerifyTrust from sl.interposer.dll 45%, ..." the longest first
    std::string stoodMost(size_t most) const;  // "NtWaitForSingleObject 52%, ..."

private:
    size_t looks_ = 0;
    uint64_t ms_ = 0;
    std::map<std::string, uint64_t> asked_, stood_;
};

// What a library says of its steps on the way (Streamline's information lines), and how long it was silent after each
class Silences {
public:
    static constexpr size_t kWord = 70;  // the bytes of a word kept
    void begin(uint64_t ms);
    void said(uint64_t ms, const std::string& word);
    // "3.4 s after \"At least one plugin requires DRS\", ..." the longest first; "" when it said nothing
    std::string longest(uint64_t now, size_t most) const;

private:
    struct Silence {
        uint64_t ms = 0;
        std::string after;
    };
    static constexpr uint64_t kLeastMs = 100;
    bool spoke_ = false;
    Silence last_;  // the last word and when it came (begun: the beginning)
    std::vector<Silence> silences_;
};

// "[time][streamline][info][tid][uptime]file:line[function] words" as "file:line[function] words", no line's end
std::string withoutStamps(const std::string& line);

}  // namespace uagfx::threadlooks
