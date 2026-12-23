#pragma once
#include <cstdint>
#include <string>

namespace uagfx::logfiles {

// 2.8: a log file at most this big - then the start of the game's log is set aside (part) and a new part goes on.
constexpr uint64_t kCap = 32ull << 20;

// 3.0.3-beta.1: a game started while another runs writes logs of its own - the first one no running game writes of
// "x\a.log", "x\a-2.log" ... "x\a-<kSlots>.log" (win/log.cpp openFree)
constexpr int kSlots = 8;
std::string slotted(const std::string& path, int slot);  // slot 1 (or less): the path itself
std::string previous(const std::string& path);  // the previous game's log: "x\a.log" -> "x\a.prev.log"
std::string part(const std::string& path);      // the start of a long one: "x\a.log" -> "x\a.1.log"
std::string folderOf(const std::string& path);  // "x\y\a.log" -> "x\y"; "" with no backslash
// 3.0.11-beta.61: the time of day (seconds) of the log's line holding `at`, by its "HH:MM:SS" start; -1 none
int secondsAt(const std::string& log, size_t at);
// 3.0.16-beta.15 (R-TZUA5M: a game closed and started again 3 s later - the watcher read the new game's open log and
// sent a «crash»): a log's first line (its game's start, to the millisecond); which file now holds the watched game's
// log - its start line `start` heading the log, the start set aside of a long one (part) or the previous game's
enum class Which { Now, Previous, None };
std::string firstLine(const std::string& log);
Which whichLog(const std::string& start, const std::string& now, const std::string& nowPart,
               const std::string& prev);
// 3.0.27-beta.56 (R-7M6GFQ: the watcher was 18 s on the network before it looked, its game closed by then and started
// again - the new game's log, still running, went as a «crash»): the process a log's first line names («... loaded in
// C:\x\uaRO.exe (process 19164) - ...», 3.0.24-beta.141), 0 for none; the watched process's log by it, else by `start`
unsigned long processOf(const std::string& line);
Which whichLog(unsigned long process, const std::string& start, const std::string& now, const std::string& nowPart,
               const std::string& prev);

}  // namespace uagfx::logfiles
