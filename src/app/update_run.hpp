#pragma once
#include <cstdint>
#include <functional>
#include <string>

#include "core/update_check.hpp"

namespace uagfx::app {

// 2.10: updates with no .bat and no console (core/update_check; 3.0.0-beta.2: from the GitHub branch of the computer's
// channel): what the settings app's update, rollback, repair and the downloads of DLSS and the AI models run - on a
// thread of the progress window.

struct Step {  // where it is, for the progress window
    // .45: WaitApp; 3.0.28-beta.36: Check (asking the branch), Pack (the texture pack written anew)
    enum What { Download, Wait, WaitApp, Install, Dlss, Models, Done, Check, Pack } what = Download;
    uint64_t done = 0, total = 0;  // the downloads: bytes; the pack: pictures
    std::wstring title;            // the window's heading from now on; empty: as it is
};
using Report = std::function<bool(const Step&)>;  // false: stop - before any file of the game's folder changed

// 3.0.24-beta.45 (the owner: «нажал руками обновить, оно не закрыло лаунчер и начало устанавливать, а установка при
// открытом лаунчере не работает»): the settings app's window class; the files go in only with the game and that app
// closed (core/update_gate: the game waited for, the app asked to close - once a window - and waited for); false and
// "stopped" when the player stops it
constexpr wchar_t kAppWindowClass[] = L"uaroGraphicsSettings";
bool waitToInstall(const std::wstring& dir, const Report& report, std::wstring& error);
// The update's own log, uaro-graphics\logs\uaro-graphics-update.log: a line a step (the watchdog's files read it)
void updateLog(const std::wstring& dir, const std::string& words);

struct CheckResult {
    bool ok = false;
    update::Channel channel = update::Channel::Release;  // 3.0.0-beta.2: the branch asked
    update::Manifest branch;                             // its update.ini
    std::string offer;  // the version to offer, "" none
    bool back = false;  // 3.0.5-beta.1: the offer takes a beta back to the release («Реліз» chosen over it)
    std::string error;  // !ok: why, in English
};
// 3.0.0-beta.2: the computer's channel - uaro-graphics.ini's [update] channel, else by the installed build
// (update::channelOf).
update::Channel channelOf(const std::wstring& dir);
// 3.0.11-beta.56: the site's anonymous count of installs, at most every 12 hours; 3.0.11-beta.61: with the first
// game's outcome once it is whole - at once when `firstNow` (the watcher, that game just closed)
void pingInstall(const std::wstring& dir, update::Channel channel, bool firstNow = false);
// The update.ini of the channel's branch read now and kept as uaro-graphics\update.ini - its text, then this
// computer's [local] section - for the game's next start; the version to offer what is installed.
// `count`: the site's count of installs told after it - not by an update the player waits for
CheckResult checkNow(const std::wstring& dir, bool count = true);
// 3.0.28-beta.36: whether `dir`'s disk has `bytes` free; false and the words of it ("the disk has 5 MB free, ...")
bool roomFor(const std::wstring& dir, uint64_t bytes, std::string& error);
std::string installedVersion(const std::wstring& dir);  // uaro-graphics\version.txt's, else this app's
std::string skipped(const std::wstring& dir);  // [local] skip: the version rolled back from, "" none
void setSkipped(const std::wstring& dir, const std::string& version);
// 3.0.0-beta.2: the kept branch's text gone, [local] kept - after a channel switch the game's start asks nothing of
// the channel left until the next check
void forgetBranch(const std::wstring& dir);
bool nvidiaHere();  // a card of NVIDIA's among the adapters (DLSS)

// The branch's package downloaded into uaro-graphics\update (kept while it is the named one: a stop does not lose
// it), checked (its size and SHA-256), unpacked; the game waited for; put in (app/installer, all or nothing) and
// finished; then DLSS on an NVIDIA card when its version is not the branch's (a failure there leaves DLSS as it was).
// `repair`: installer::putPackage's. false and why for the player.
bool runUpdate(const std::wstring& dir, const update::Manifest& m, bool repair, const Report& report,
               std::wstring& error);
// The setup's: the package it carries (the zip's bytes) put in the same way; DLSS from the branch when it answers.
bool runInstall(const std::wstring& dir, std::string zip, const Report& report, std::wstring& error);
bool runDlss(const std::wstring& dir, const update::Manifest& m, const Report& report, std::wstring& error);
bool runModels(const std::wstring& dir, const update::Manifest& m, const Report& report, std::wstring& error);

}  // namespace uagfx::app
