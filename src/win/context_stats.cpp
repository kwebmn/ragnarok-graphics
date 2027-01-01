#include "win/context.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <string>

#include "core/effect_groups.hpp"
#include "core/frame_pace.hpp"
#include "core/light_mode.hpp"
#include "core/outdoors.hpp"
#include "core/texture_levels.hpp"
#include "core/usage.hpp"
#include "core/version.hpp"
#include "pad/win/client_memory.hpp"
#include "win/address_space.hpp"
#include "win/crisp/crisp.hpp"
#include "win/fast_clock.hpp"
#include "win/frame_recent.hpp"
#include "win/game_camera.hpp"
#include "win/log.hpp"
#include "win/part_marks.hpp"
#include "win/paths.hpp"
#include "win/picture_draw.hpp"
#include "win/profiler.hpp"
#include "win/qpc.hpp"
#include "win/real_ddraw.hpp"
#include "win/safe_read.hpp"
#include "win/sharp_frames.hpp"
#include "win/sharp_specks.hpp"
#include "win/startup.hpp"
#include "win/text_sizes_hook.hpp"
#include "win/texture_hook.hpp"
#include "win/thread_time.hpp"
#include "win/ui_cost.hpp"
#include "win/updates_hook.hpp"

// What is told: the log's lines of the frames and the window, the statistics of the settings played with
namespace uagfx::win {
namespace {

// The window in front, for the log: its class and its program (no title: it may name the player).
std::string foregroundName() {
    const HWND fg = GetForegroundWindow();
    if (!fg) return "no window";
    char cls[64] = "";
    GetClassNameA(fg, cls, sizeof cls);
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    std::string exe = "an unknown program";
    using QueryName = BOOL(WINAPI*)(HANDLE, DWORD, LPSTR, PDWORD);
    static const auto query = reinterpret_cast<QueryName>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "QueryFullProcessImageNameA")));
    if (HANDLE p = query ? OpenProcess(0x1000 /* PROCESS_QUERY_LIMITED_INFORMATION */, FALSE, pid) : nullptr) {
        char path[MAX_PATH];
        DWORD n = MAX_PATH;
        if (query(p, 0, path, &n)) {
            exe = std::string(path, n);
            const size_t slash = exe.find_last_of("\\/");
            if (slash != std::string::npos) exe = exe.substr(slash + 1);
        }
        CloseHandle(p);
    }
    return std::string("\"") + cls + "\" of " + exe;
}

}  // namespace

// 2.2.1: the settings played with, a line a stretch (core/usage.hpp) - with the player's leave only, while the game is
// in front and shows a map; the setup looked at once a second, not each frame.
void Context::noteUsage(bool foreground, long outWidth, long outHeight, const GpuTiming* gpu) {
    const ULONGLONG now = GetTickCount64();
    const double seconds = usageLast_ ? double(now - usageLast_) / 1000.0 : 0.0;
    usageLast_ = now;
    if (!config.statsSend || !foreground || map_.empty() || !renderer) return;
    if (!usage_.begun()) {
        const Startup& s = startup();
        usage::Machine m;
        m.version = kVersion;
        m.card = s.adapter;
        m.api = s.choice.renderer != Renderer::Uaro ? "system" : s.choice.api == Api::D3d11 ? "d3d11" : "d3d12";
        m.vendor = s.vendor;
        m.vramMb = s.vramMb;
        m.level = s.cardLevel;
        m.cpu = s.computer.cpu;  // 2.5.15
        m.cores = s.computer.cores;
        m.threads = s.computer.threads;
        m.ramMb = s.computer.ramMb;
        m.remote = renderer->remote();  // 2.2.2
        LARGE_INTEGER q;
        QueryPerformanceCounter(&q);
        usage_.begin(m, uint64_t(q.QuadPart) * 0x9e3779b97f4a7c15ull ^ (uint64_t(GetCurrentProcessId()) << 32) ^ now);
    }
    if (!usageSetupAt_ || now - usageSetupAt_ >= 1000) {
        usageSetupAt_ = now;
        usage::Setup u;
        u.game = std::to_string(gameWidth()) + "x" + std::to_string(gameHeight());
        u.output = std::to_string(outWidth) + "x" + std::to_string(outHeight);
        u.dlss = config.dlss;
        u.preset = effect_groups::presetToken(config.effects.preset);
        for (int g = 0; g < kEffectGroups; ++g)
            u.groups += std::string(g ? "," : "") + effect_groups::groupWord(g) + ":" +
                        (config.effects.groups[g] ? "1" : "0") + ":" + std::to_string(config.effects.groupStrength[g]);
        const EffectSettings drawn = enhanced_ ? effects() : effectsOff();
        for (int i = 0; i < effect_groups::memberCount(); ++i) {
            const effect_groups::Member& m = effect_groups::members()[i];
            if (drawn.*m.on) u.effects += std::string(u.effects.empty() ? "" : ",") + m.key;
        }
        u.aiKinds = enhanced_ ? aiKindsShown(config.aiNow) : 0;
        u.aiModel = config.ai.model + "/" + config.ai.spriteModel;
        // 2.2.2; 3.0.29-beta.43: the one in force - 30 on the battery ([frames] battery_fps): two players at 27-32
        // frames looked held back by their computers
        u.fpsLimit = light::fpsLimit(config.fpsLimit, light_);
        u.vsync = config.vsync;
        u.safe = usageSafe_;
        usageSetup_ = u;
    }
    double gpuMs = -1.0;
    if (gpu && gpu->serial != usageGpuSerial_) {
        usageGpuSerial_ = gpu->serial;
        gpuMs = gpu->gpuMs;
        usageSafe_ = gpu->safeShaders > 0;
    }
    std::string lines;
    if (light_.battery != usageBattery_) {  // 3.0.29-beta.43
        usageBattery_ = light_.battery;
        usage_.change(usageBattery_ ? "battery 0 -> 1" : "battery 1 -> 0", lines);
    }
    usage_.frame(seconds, outdoors(map_), gpuMs, usageSetup_, lines);
    writeUsage(lines);
}

// The lines to uaro-graphics\usage.jsonl, which the settings app sends and empties; past 4 MB nothing more (the app
// not run for long, or no leave in it any more).
void Context::writeUsage(const std::string& lines) {
    if (lines.empty()) return;
    const std::string path = gameDir() + "\\uaro-graphics\\usage.jsonl";
    WIN32_FILE_ATTRIBUTE_DATA a{};
    const bool full = GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &a) &&
                      (a.nFileSizeHigh || a.nFileSizeLow > (4u << 20));
    if (full) return;
    std::ofstream f(path, std::ios::binary | std::ios::app);
    f.write(lines.data(), std::streamsize(lines.size()));
}

// 0.10 logs: with frame generation on the game stood still twice for seconds - minimised, it turned out, and the log
// could not say why. Now it says when the window goes behind another or is minimised, which window took the front,
// and when it is back.
void Context::noteWindow(bool minimized, bool foreground) {
    const uint64_t now = GetTickCount64();
    std::string line;
    if (minimized != minimized_) {
        minimized_ = minimized;
        if (minimized) {
            minimizedAt_ = now;
            line = "the game's window is minimized, nothing is drawn (in front: " + foregroundName() + ")";
        } else {
            char text[96];
            std::snprintf(text, sizeof text, "the game's window is back after %.1f s",
                          double(now - minimizedAt_) / 1000.0);
            line = text;
        }
    } else if (!minimized && foreground != foreground_) {
        foreground_ = foreground;
        if (!foreground) {
            behindAt_ = now;
            line = "the game's window is behind " + foregroundName();
        } else {
            char text[96];
            std::snprintf(text, sizeof text, "the game's window is in front again after %.1f s",
                          double(now - behindAt_) / 1000.0);
            line = text;
        }
    }
    if (line.empty() || windowLines_ > 40) return;
    ++windowLines_;
    LOG_INFO("%s%s", line.c_str(), windowLines_ > 40 ? " (its changes are not logged any more)" : "");
}

// 3.0.19-beta.51 (R-EWK4E4: moc_fild10's 3D view at 56.6 fps under its limit of 60, each side some 7 ms to spare a
// frame - frames lost in jerks; core/frame_pace): this present's frame by its parts - the game's own from the last
// present's end, ours, the renderer's - with the game's archive reads in it. Not a loading picture's, nor one behind
// another window, nor the first after such or after a present cut short.
void Context::notePace(double from, double rendererMs, bool counts) {
    const double end = qpc::nowMs();
    framepace::GameFrame f;
    takeFrameReads(f);
    Profiler::get().shown();  // 3.0.28-beta.8: every one, a loading picture's and the first after it too
    const bool whole = paceBegun_ == paceEnded_ + 1;
    paceEnded_ = paceBegun_;
    f.draws = paceWork_;  // 3.0.19-beta.52
    paceWork_ = 0;
    if (renderer && renderer->remote()) {  // 3.0.28-beta.42
        const gpu::BridgeTimes now = renderer->bridgeTimes();
        f.sentMb = std::max(0.0, now.megabytes - paceBridge_.megabytes);
        f.roomMs = std::max(0.0, now.roomMs - paceBridge_.roomMs);
        f.full = now.full - paceBridge_.full;
        paceBridge_ = now;
    }
    if (counts && whole && !paceSkipped_ && paceEnd_ > 0.0) {
        f.made = std::max(0.0, from - paceEnd_);
        f.renderer = rendererMs;
        f.own = std::max(0.0, end - from - rendererMs);
        const gpu::RunMark& a = paceRunEnd_;
        const gpu::RunMark& b = paceRunFrom_;
        if (a.tsc && b.tsc > a.tsc && b.cycles >= a.cycles)
            f.ran = framepace::ranOf(f.made, b.cycles - a.cycles, b.tsc - a.tsc);
        framerecent::add(f);  // 3.0.22-beta.2: an NPC's talk opening told by its frames
        pace_.add(f);
    }
    paceSkipped_ = !counts;
    paceEnd_ = end;
    paceRunEnd_ = gpu::RunMark::now();
}

void Context::logStats(bool final) {
    const DWORD now = GetTickCount();
    if (!stats_.since) stats_.since = now;
    if (stats_.cpuMs < 0.0) stats_.cpuMs = threadCpuMs();
    const DWORD ms = now - stats_.since;
    if (!final && ms < 30000) return;
    // 2.5.15: how much of a core the game's thread had - its own work and ours in it, not its waits
    char busy[96] = "";
    if (ms && stats_.frames)
        std::snprintf(busy, sizeof busy, "; the game's thread busy %.0f %% of a core (%.1f ms a frame)",
                      (threadCpuMs() - stats_.cpuMs) * 100.0 / ms, (threadCpuMs() - stats_.cpuMs) / stats_.frames);
    char full[96] = "";  // 2.5.18
    if (fullColourTextures())
        std::snprintf(full, sizeof full, "; %u textures written in full colour so far (%u MB waiting)",
                      fullColourTextures(), unsigned(TextureLevels::fullBytes() >> 20));
    if (stats_.frames || stats_.readBacks)
        LOG_INFO("%u frames in %.1f s (%.1f fps), %u reads of the frame from the GPU%s%s%s%s%s", stats_.frames,
                 ms / 1000.0, ms ? stats_.frames * 1000.0 / ms : 0.0, stats_.readBacks, crisp::stats().c_str(),
                 sharpframes::stats().c_str(), sharpspecks::stats().c_str(), busy, full);
    if (const std::string pace = pace_.line(); !pace.empty()) LOG_INFO("%s", pace.c_str());  // 3.0.19-beta.51
    pace_.clear();
    // 3.0.18-beta.161 (the owner: «делай 1 и 2» - the costs measured before the game's access is redone): the
    // driver's own work at a present, the game's memory it read (each read a call into Windows) and the controller's
    // checks of that memory (a VirtualQuery each)
    if (stats_.frames) {
        uint32_t checks = 0;
        double checksMs = 0;
        uapad::clientmem::takeQueries(checks, checksMs);
        const std::string reads = takeReadTally();
        tellFastClock();  // 3.0.28-beta.13
        if (const std::string parts = partTimes().take(18); !parts.empty())
            LOG_INFO("%s; %s; %s", parts.c_str(), takeWordsCounts().c_str(),  // 3.0.18-beta.177: GDI's measures
                     takeTextSizesCounts().c_str());
        // 3.0.29-beta.50: the interface drawn at the scene's end (endScene) counted in - left out till then
        LOG_INFO("the driver's frame: %.2f ms of its own work at a present (the renderer's present apart, the "
                 "interface's drawing counted in); %s; the controller's memory checks %.0f a frame (%.2f ms); %u "
                 "reads of places gone (3.0.18-beta.165)",
                 stats_.ownMs / stats_.frames, reads.empty() ? "game memory: none read" : reads.c_str(),
                 checks / double(stats_.frames), checksMs / stats_.frames, saferead::takeFaults());
    }
    tellAddressSpace(final);  // 3.0.22-beta.42
    // 3.0.11-beta.55 (R-9PP79T): the new interface's pictures painted meanwhile, and what they cost
    if (const std::string paints = uicost::take(); !paints.empty())
        LOG_INFO("interface: pictures painted in %.0f s - %s", ms / 1000.0, paints.c_str());
    stats_ = Stats{};
    stats_.since = now;
    stats_.cpuMs = threadCpuMs();
}

}  // namespace uagfx::win
