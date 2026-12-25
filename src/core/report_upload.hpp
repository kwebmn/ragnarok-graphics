#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace uagfx::report {

// 0.51: reports to the developers - uaro.kiev.ua's POST /api/graphics/reports (the site's admin lists them for 90
// days). The settings app sends one from «Звернення» (2.13, app/reports), and, with [report] auto = 1, its watcher
// sends one when a game ended badly (reasonOfLog).

struct Upload {
    std::string reason = "manual";  // manual, start-failed, crash, gpu-lost
    bool automatic = false;
    std::string version, gpu, windows, api, comment;
    std::string report;                                       // the Diagnostics page's report
    std::vector<std::pair<std::string, std::string>> files;   // name -> text (logs, the ini)
    // 0.52: name -> a BMP's bytes - the pictures the texture pack has none of (uaro-graphics\missing\, 0.49.1)
    std::vector<std::pair<std::string, std::string>> images;
    std::string dump;  // 0.52: uaro-graphics\crash.dmp's bytes (win/crash.cpp), "" none
    // 1.8.1: name -> a JPEG's bytes - the player's screenshots of the last day (app/shots.hpp), when asked
    std::vector<std::pair<std::string, std::string>> shots;
    // 2.13: «Звернення» - the computer's random key (its reports come back to it, app/reports) and what the player
    // says it is: "graphics", "crash", "slow", "other"; "" leaves them out
    std::string computer, kind;
};
constexpr size_t kMostComment = 4000;  // 2.13 (2000 before): bytes of the player's words
constexpr size_t kMostShots = 6;
constexpr size_t kMostDump = 2u << 20;  // a bigger one stays at home
constexpr size_t kMostImages = 64;
constexpr size_t kMostFiles = 8;  // 3.0.3-beta.1: the site takes 8 files at most (the logs and the ini)
std::string base64(const std::string& bytes);
// 3.0.24-beta.31 (R-QYF9Z9): a second minidump as one of the report's files - its name and .b64, base64 (the site's
// one dump field keeps the newer); none ("", "") past the site's one file (kMostFileText letters: the whole report
// would be refused)
constexpr size_t kMostFileText = 1600000;  // GraphicsReportController MAX_FILE
std::pair<std::string, std::string> dumpAsFile(const std::string& name, const std::string& bytes);

// The request's JSON (the site's fields; text made valid UTF-8).
std::string uploadJson(const Upload& u);
// Bytes that are no UTF-8 (a path in the system's code page) as '?': the site reads JSON as UTF-8 only.
std::string validUtf8(const std::string& text);
// The last `most` bytes of a log from the start of a line, a line saying how much was left out first.
std::string tailOf(const std::string& text, size_t most);
// The site's answer {"code":"R-XXXXXX"}: the code.
bool codeOf(const std::string& answer, std::string& code);

// What went wrong in a game, from its uaro-graphics.log after it ended: "start-failed" (the uaRO renderer did not
// start), "gpu-lost" (the graphics card was lost), "crash" (the renderer ran and the game ended without closing it;
// 3.0.18-beta.3: "hang" when the hang watch told it standing still meanwhile),
// "" when nothing did.
std::string reasonOfLog(const std::string& log);
// 3.0.27-beta.65 (R-J4858J and three more of one second): the same with the game's exit code known - one ended from
// outside (the Task Manager's 1, Windows shutting down) whose log is only cut short did not go badly: ""
std::string reasonOfEnd(const std::string& log, uint32_t exitCode);
// 3.0.22-beta.8 (R-JW5W4N): the log tells the 64-bit renderer's death - however the driver words it («... exited ...»,
// «... is gone ...»: win/gpu/remote.cpp setLost), its line ends «the picture stops here»
bool rendererDied(const std::string& log);
// The graphics API the game's last start drew with, from its log: "d3d12", "d3d11", "system" (the system's
// DirectDraw: the renderer could not start), "" unknown.
std::string apiOfLog(const std::string& log);

}  // namespace uagfx::report
