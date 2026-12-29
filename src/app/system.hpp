#pragma once
#include <string>
#include <vector>

#include "core/settings/screen.hpp"
#include "win/system_probe.hpp"

namespace uagfx::app {

// What the Screen and Diagnostics pages need from Windows (stage 2 spec §5, §7), read once at start.
struct SystemInfo {
    win::WindowsVersion windows;
    bool d3d12Probed = false;  // only on Windows 10 and newer
    win::D3D12Probe d3d12;
    win::D3D11Probe d3d11;                        // 0.46: on every Windows
    std::vector<win::AdapterProbe> adapters;      // 0.50.2: every card, the fast one first
    std::string gpuDriver;                        // "32.0.15.6094": the main adapter's driver, "" when unknown
    std::vector<settings::MonitorInfo> monitors;  // as the driver numbers them: 0 = the main one
    settings::Frame frame;                        // the game window's frame: its own or ours, the larger
    bool elevated = false;                        // this app runs as administrator
    Computer computer;                             // 2.5.15: the processor, the memory, the power (the report)
};
SystemInfo probeSystem();

// Whether uaRO.exe from this folder runs (spec §4.1); a uaRO.exe whose path cannot be read counts as running.
bool gameRunning(const std::wstring& gameExe);
int gameWindows(const std::wstring& gameExe);  // 3.0.18-beta.206: its processes (those whose path can be read)
// 3.0.1: whether a program runs from this very file (the other client runs the same names from its own folder); one
// whose path cannot be read (run as administrator) counts as this one.
bool running(const std::wstring& exe);
// 3.0.17-beta.19 (the owner: the update waited for a game that was not open): this folder's uaRO.exe running for 15 s
// and more without a window of its own (it hung before making one - setup.exe's wait, say)
bool gameHung(const std::wstring& gameExe);
// Those closed, and setup.exe of the same folder; true when none of them runs any more
bool closeHungGame(const std::wstring& gameExe);
// 3.0.1-beta.7: whether Windows has XAudio2 2.9 (Windows 10 and later): our mss32.dll plays through it.
bool hasXAudio2();
long long diskFree(const std::wstring& dir);  // 3.0.28-beta.36: bytes free for this player there, -1 not known
// 2.10: a pause of the update's own thread while it waits for the game to close.
void waitMs(unsigned ms);
bool elevatedNow();  // 2.10: this process runs as administrator
// 2.11: UARO_LAUNCHER=1 in this process's environment - the game it starts inherits it, and the driver then plays
// at once instead of opening the launcher «Гра».
void markOurStart();
// 2.13: 32 random hex digits (a GUID's) - the computer's key for «Звернення» (app/reports)
std::string randomKey();
// 3.0.24-beta.45 (the owner: «нажал руками обновить, оно не закрыло лаунчер и начало устанавливать»): the settings
// app's main window (by its class; nullptr when none is open), asked to close for an update - the registered message
// closeForUpdateMessage, which it answers as «ОНОВИТИ» does (its changes kept, no question)
void* appWindow();
void askAppToClose(void* window);
unsigned closeForUpdateMessage();
std::string processName(unsigned long pid);  // its exe's file name ("uaro-graphics.exe"), "" when it is gone
std::string nowStamp();                      // the local time, "2026-11-28 05:01:46"
// One writing run at a time (an update, a repair, a rollback, the removal, the setup): two would put files over each
// other - the later one waits here up to 10 minutes for the first; the handle for oneRunEnd (nullptr: no guard)
void* oneRunBegin();
void oneRunEnd(void* guard);

}  // namespace uagfx::app
