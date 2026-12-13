#include "win/voice_input.hpp"

#include <windows.h>
#include <cpuid.h>

#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "core/layout.hpp"
#include "core/voice_lang.hpp"
#include "core/voice_model.hpp"
#include "core/voice_pipe.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/real_ddraw.hpp"

namespace uagfx::win::voice {
namespace {

using voiceline::Problem;
using voiceline::State;

enum class Role : uint8_t { Listen, Download, Check };

// One run of uaro-voice.exe: its process, our end of its input, which run its lines are of
struct Run {
    HANDLE process = nullptr, in = nullptr;
    unsigned id = 0;
};

// A line read by a run's reader thread (or its end: `ended`, the process's exit code)
struct Line {
    unsigned id = 0;
    Role role = Role::Listen;
    voicepipe::Message m;
    bool ended = false;
    DWORD code = 0;
};

// The driver's MinGW has no std::mutex (its «win32» threads): Windows' own lock
SRWLOCK g_lock = SRWLOCK_INIT;
struct Held {
    Held() { AcquireSRWLockExclusive(&g_lock); }
    ~Held() { ReleaseSRWLockExclusive(&g_lock); }
    Held(const Held&) = delete;
    Held& operator=(const Held&) = delete;
};
std::deque<Line> g_lines;  // the readers fill it, tick() empties it
bool g_cpuAsked = false, g_cpu = false;
ULONGLONG g_modelsAt = 0;  // when the models' files were looked at last (once a second at most)
bool g_models = false;
unsigned g_nextId = 1;
HANDLE g_job = nullptr;

struct ReaderArgs {
    HANDLE out, process;  // the reader's own: it closes them
    unsigned id;
    Role role;
};

DWORD WINAPI reader(LPVOID p) {
    std::unique_ptr<ReaderArgs> a(static_cast<ReaderArgs*>(p));
    std::string buffer;
    char buf[4096];
    for (;;) {
        DWORD n = 0;
        if (!ReadFile(a->out, buf, sizeof buf, &n, nullptr) || n == 0) break;
        buffer.append(buf, n);
        const std::vector<std::string> got = voicepipe::lines(buffer);
        Held held;
        for (const std::string& l : got) {
            Line x;
            x.id = a->id;
            x.role = a->role;
            if (voicepipe::parse(l, x.m)) g_lines.push_back(std::move(x));
        }
    }
    DWORD code = 0;
    if (a->process) {
        WaitForSingleObject(a->process, 3000);
        GetExitCodeProcess(a->process, &code);
        CloseHandle(a->process);
    }
    CloseHandle(a->out);
    Line end;
    end.id = a->id;
    end.role = a->role;
    end.ended = true;
    end.code = code;
    Held held;
    g_lines.push_back(std::move(end));
    return 0;
}

std::string ourFolder() { return gameDir() + "\\uaro-graphics"; }
std::string modelsDir() { return gameDir() + "\\" + layout::kVoice; }

// uaro-voice.exe with `args`, its output and input ours by pipes (only those two handles inherited), in the job that
// ends it with the game; false and why
bool launch(Run& r, Role role, const std::string& args, std::string& error) {
    const std::string exe = ourFolder() + "\\uaro-voice.exe";
    if (!fileExists(exe)) {
        error = "no uaro-voice.exe in uaro-graphics";
        return false;
    }
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
    HANDLE outRead = nullptr, outWrite = nullptr, inRead = nullptr, inWrite = nullptr;
    if (!CreatePipe(&outRead, &outWrite, &sa, 0)) {
        error = "CreatePipe " + std::to_string(GetLastError());
        return false;
    }
    if (!CreatePipe(&inRead, &inWrite, &sa, 0)) {
        error = "CreatePipe " + std::to_string(GetLastError());
        CloseHandle(outRead);
        CloseHandle(outWrite);
        return false;
    }
    SetHandleInformation(outRead, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(inWrite, HANDLE_FLAG_INHERIT, 0);
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    std::vector<char> room(size ? size : 1);
    auto* list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(room.data());
    HANDLE inherit[2] = {inRead, outWrite};
    const bool listed = size && InitializeProcThreadAttributeList(list, 1, 0, &size) &&
                        UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherit, sizeof inherit,
                                                  nullptr, nullptr);
    STARTUPINFOEXA si{};
    si.StartupInfo.cb = listed ? sizeof(STARTUPINFOEXA) : sizeof(STARTUPINFOA);
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput = inRead;
    si.StartupInfo.hStdOutput = outWrite;
    si.StartupInfo.hStdError = outWrite;
    si.lpAttributeList = listed ? list : nullptr;
    PROCESS_INFORMATION pi{};
    std::string line = "\"" + exe + "\" " + args;
    const DWORD flags = CREATE_NO_WINDOW | CREATE_SUSPENDED | (listed ? EXTENDED_STARTUPINFO_PRESENT : 0);
    const std::string dir = ourFolder();
    const BOOL ok = CreateProcessA(exe.c_str(), &line[0], nullptr, nullptr, TRUE, flags, nullptr, dir.c_str(),
                                   &si.StartupInfo, &pi);
    const DWORD why = GetLastError();
    if (listed) DeleteProcThreadAttributeList(list);
    CloseHandle(inRead);
    CloseHandle(outWrite);
    if (!ok) {
        CloseHandle(outRead);
        CloseHandle(inWrite);
        error = "Windows did not start uaro-voice.exe (" + std::to_string(why) + ")";
        return false;
    }
    if (!g_job) {
        g_job = CreateJobObjectA(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
        li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (g_job) SetInformationJobObject(g_job, JobObjectExtendedLimitInformation, &li, sizeof li);
    }
    // a job the game is in already may refuse it: its input's end still ends it with the game
    if (g_job) AssignProcessToJobObject(g_job, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    r.process = pi.hProcess;
    r.in = inWrite;
    r.id = g_nextId++;
    HANDLE own = nullptr;
    DuplicateHandle(GetCurrentProcess(), pi.hProcess, GetCurrentProcess(), &own,
                    SYNCHRONIZE | PROCESS_QUERY_INFORMATION, FALSE, 0);
    auto* a = new ReaderArgs{outRead, own, r.id, role};
    HANDLE t = CreateThread(nullptr, 0, reader, a, 0, nullptr);
    if (t) {
        CloseHandle(t);
    } else {
        delete a;
        CloseHandle(outRead);
        if (own) CloseHandle(own);
    }
    return true;
}

void order(Run& r, voicepipe::OrderKind k, const std::string& value = std::string()) {
    if (!r.in) return;
    const std::string l = voicepipe::orderLine(k, value);
    DWORD written = 0;
    WriteFile(r.in, l.data(), DWORD(l.size()), &written, nullptr);
}

// The run let go: asked to end (its input closed - it ends by itself), or ended at once
void end(Run& r, bool kill) {
    if (r.process && kill) TerminateProcess(r.process, 1);
    if (r.in) {
        if (!kill) order(r, voicepipe::OrderKind::Quit);
        CloseHandle(r.in);
    }
    if (r.process) CloseHandle(r.process);
    r = Run{};
}

constexpr DWORD kIllegalInstruction = 0xC000001D;

struct Listening {
    Run run;
    State state = State::Off;
    Problem problem = Problem::None;
    uint32_t code = 0;
    std::string detail, language, heard;
    bool paused = false;
    ULONGLONG pausedAt = 0;
    std::vector<std::string> phrases;
    bool speech = false, dropped = false, silent = false;
    int told = 0;  // log lines from it (60 at most)
};
Listening g_listen;

struct Downloading {
    Run run;
    Download d;
    bool done = false;
};
Downloading g_down;

void fail(Problem p, uint32_t code, const std::string& detail) {
    g_listen.state = State::Failed;
    g_listen.problem = p;
    g_listen.code = code;
    g_listen.detail = detail;
    LOG_INFO("voice: stopped - problem %d (0x%08X): %s", int(p), unsigned(code), detail.c_str());
}

void onListen(const Line& x) {
    Listening& l = g_listen;
    if (x.ended) {  // gone by itself (ended by us, its id is no more the run's): its handles closed
        end(l.run, false);
        if (l.state == State::Starting || l.state == State::Listening)
            fail(x.code == kIllegalInstruction ? Problem::OldCpu : Problem::NoHelper, x.code, "uaro-voice.exe ended");
        return;
    }
    const voicepipe::Message& m = x.m;
    switch (m.kind) {
    case voicepipe::Kind::Ready:
        if (l.paused) break;
        l.state = State::Listening;
        LOG_INFO("voice: listening (Whisper on %d threads, %s)", m.threads, l.language.c_str());
        break;
    case voicepipe::Kind::Speech:
        if (l.paused) break;
        l.speech = true;
        l.silent = false;
        break;
    case voicepipe::Kind::Heard:
        if (l.paused) break;
        l.phrases.push_back(m.text);
        l.heard = m.language;
        if (l.told++ < 60)
            LOG_INFO("voice: a phrase heard (%s, %d ms, %zu bytes)", m.language.c_str(), m.ms, m.text.size());
        break;
    case voicepipe::Kind::Faded:  // a cough: no words to wait for
        if (!l.paused) l.dropped = true;
        break;
    case voicepipe::Kind::Dropped:
        if (l.paused) break;
        l.dropped = true;
        if (l.told++ < 60)
            LOG_INFO("voice: Whisper's words dropped (%s, %d ms, %zu bytes): no speech in them", m.language.c_str(),
                     m.ms, m.text.size());
        break;
    case voicepipe::Kind::Silent:
        l.silent = true;
        LOG_INFO("voice: only digital silence from the microphone (muted, or Windows' privacy settings)");
        break;
    case voicepipe::Kind::Fail:
        fail(voiceline::problemOf(m.problem), m.code, m.problem + ": " + m.text);
        end(l.run, false);
        break;
    case voicepipe::Kind::Log:
        if (l.told++ < 60) LOG_INFO("voice: %s", m.text.c_str());
        break;
    default:
        break;
    }
}

void onDownload(const Line& x) {
    Downloading& g = g_down;
    if (x.ended) {  // done (it ends by itself) or failed: its handles closed
        end(g.run, false);
        if (g.d.running && !g.done && g.d.error.empty())
            g.d.error = "uaro-voice.exe ended (" + std::to_string(x.code) + ")";
        if (g.d.running) LOG_INFO("voice: the models' download ended - %s", g.done ? "done" : g.d.error.c_str());
        g.d.running = false;
        return;
    }
    const voicepipe::Message& m = x.m;
    if (m.kind == voicepipe::Kind::Got) {
        g.d.done = m.done;
        g.d.total = m.total;
    } else if (m.kind == voicepipe::Kind::Done) {
        g.done = true;
        g.d.done = g.d.total;
        g_modelsAt = 0;
        if (g_listen.problem == Problem::NoModel || g_listen.problem == Problem::Model) {  // the next start may go
            g_listen.problem = Problem::None;
            g_listen.state = State::Off;
        }
    } else if (m.kind == voicepipe::Kind::Fail) {
        g.d.error = m.text;
    } else if (m.kind == voicepipe::Kind::Log) {
        LOG_INFO("voice: %s", m.text.c_str());
    }
}

void onCheck(const Line& x) {
    if (x.ended) {
        LOG_INFO("voice: check - uaro-voice.exe ended (%lu)", static_cast<unsigned long>(x.code));
        return;
    }
    const voicepipe::Message& m = x.m;
    if (m.kind == voicepipe::Kind::Heard || m.kind == voicepipe::Kind::Dropped)  // the check's own WAV: words shown
        LOG_INFO("voice: check - %s (%s, %d ms): %s", m.kind == voicepipe::Kind::Heard ? "heard" : "dropped",
                 m.language.c_str(), m.ms, m.text.c_str());
    else if (m.kind == voicepipe::Kind::Fail)
        LOG_INFO("voice: check - failed: %s %X %s", m.problem.c_str(), unsigned(m.code), m.text.c_str());
    else if (m.kind == voicepipe::Kind::Log)
        LOG_INFO("voice: check - %s", m.text.c_str());
    else if (m.kind == voicepipe::Kind::Done)
        LOG_INFO("voice: check - done");
}

}  // namespace

bool cpuOk() {
    if (g_cpuAsked) return g_cpu;
    g_cpuAsked = true;
    BOOL wow = FALSE;  // the game is 32-bit: under WOW64 only on a 64-bit Windows, where uaro-voice.exe can run
    if (!IsWow64Process(GetCurrentProcess(), &wow) || !wow) {
        LOG_INFO("voice: a 32-bit Windows - uaro-voice.exe (64-bit) cannot run");
        return g_cpu = false;
    }
    unsigned a = 0, b = 0, c = 0, d = 0;
    if (!__get_cpuid(1, &a, &b, &c, &d)) return g_cpu = false;
    const bool osxsave = c & (1u << 27), avx = c & (1u << 28), fma = c & (1u << 12), f16c = c & (1u << 29);
    unsigned xcr0 = 0;
    if (osxsave) {
        unsigned hi = 0;
        __asm__ volatile("xgetbv" : "=a"(xcr0), "=d"(hi) : "c"(0));
    }
    unsigned a7 = 0, b7 = 0, c7 = 0, d7 = 0;
    const bool leaf7 = __get_cpuid_count(7, 0, &a7, &b7, &c7, &d7);
    const bool avx2 = leaf7 && (b7 & (1u << 5)), bmi2 = leaf7 && (b7 & (1u << 8));
    g_cpu = osxsave && avx && fma && f16c && (xcr0 & 6u) == 6u && avx2 && bmi2;
    LOG_INFO("voice: the processor %s Whisper's build (AVX %d, AVX2 %d, FMA %d, F16C %d, BMI2 %d, AVX state %d)",
             g_cpu ? "runs" : "cannot run", int(avx), int(avx2), int(fma), int(f16c), int(bmi2),
             int((xcr0 & 6u) == 6u));
    return g_cpu;
}

bool modelsReady() {
    const ULONGLONG now = GetTickCount64();
    if (g_modelsAt && now - g_modelsAt < 1000) return g_models;  // asked each frame by the settings: the disk once a s
    g_modelsAt = now;
    const std::string dir = modelsDir();
    g_models = voicemodel::ready([&](const std::string& name) -> int64_t {
        WIN32_FILE_ATTRIBUTE_DATA a;
        if (!GetFileAttributesExA((dir + "\\" + name).c_str(), GetFileExInfoStandard, &a)) return -1;
        return int64_t((uint64_t(a.nFileSizeHigh) << 32) | a.nFileSizeLow);
    });
    return g_models;
}

// 3.0.26-beta.17: the setting's language word, auto leaning to the game's (its interface's) Ukrainian or Russian -
// short Ukrainian phrases came out likelier Russian on Whisper's own odds (core/voice_lang)
std::string leaned(const std::string& setting) {
    return voicelang::withLean(voiceline::languageCode(setting), settings::langToken(uagfx::win::language()));
}

void start(const std::string& language) {
    Listening& l = g_listen;
    l.problem = Problem::None;
    l.code = 0;
    l.detail.clear();
    l.silent = l.speech = l.dropped = false;
    l.phrases.clear();
    const std::string lang = leaned(language);
    if (!cpuOk()) return fail(Problem::OldCpu, 0, "a 32-bit Windows, or no AVX2, FMA, F16C or BMI2");
    if (!modelsReady()) return fail(Problem::NoModel, 0, "the speech models not downloaded");
    if (l.run.process) {  // running: the models still read - its language told, a paused one on again at once
        order(l.run, voicepipe::OrderKind::Language, lang);
        if (l.paused) {
            order(l.run, voicepipe::OrderKind::Resume);
            l.paused = false;
            l.state = State::Starting;
            LOG_INFO("voice: on again (the models kept), %s", lang.c_str());
        } else if (lang != l.language) {
            LOG_INFO("voice: the language now %s", lang.c_str());
        }
        l.language = lang;
        return;
    }
    std::string error;
    if (!launch(l.run, Role::Listen, "--listen --models \"" + modelsDir() + "\" --language " + lang, error))
        return fail(Problem::NoHelper, GetLastError(), error);
    l.paused = false;
    l.state = State::Starting;
    l.language = lang;
    LOG_INFO("voice: uaro-voice.exe started (%s)", lang.c_str());
}

void stop() {
    Listening& l = g_listen;
    if (l.run.process && !l.paused) {
        order(l.run, voicepipe::OrderKind::Pause);
        l.paused = true;
        l.pausedAt = GetTickCount64();
    }
    if (l.state != State::Failed) l.state = State::Off;
    l.phrases.clear();
    l.speech = l.dropped = l.silent = false;
}

void tick() {
    std::deque<Line> got;
    {
        Held held;
        got.swap(g_lines);
    }
    for (const Line& x : got) {
        if (x.role == Role::Listen && x.id == g_listen.run.id) onListen(x);
        else if (x.role == Role::Download && x.id == g_down.run.id) onDownload(x);
        else if (x.role == Role::Check) onCheck(x);
    }
    Listening& l = g_listen;
    if (l.run.process && l.paused && GetTickCount64() - l.pausedAt > 60000) {
        end(l.run, false);
        LOG_INFO("voice: uaro-voice.exe let go - a minute paused (its models' memory back)");
    }
}

State state() { return g_listen.state; }
Problem problem() { return g_listen.problem; }
uint32_t problemCode() { return g_listen.code; }
std::string problemDetail() { return g_listen.detail; }
std::string heardLanguage() { return g_listen.heard; }

std::vector<std::string> takePhrases() {
    std::vector<std::string> out;
    out.swap(g_listen.phrases);
    return out;
}

bool takeSpeech() {
    const bool was = g_listen.speech;
    g_listen.speech = false;
    return was;
}

bool takeDropped() {
    const bool was = g_listen.dropped;
    g_listen.dropped = false;
    return was;
}

bool silent() { return g_listen.silent; }

Download download() { return g_down.d; }

void startDownload(bool anew) {
    Downloading& g = g_down;
    if (g.d.running) return;
    if (anew) {  // what did not load goes: the download fetches it whole again
        if (g_listen.run.process) end(g_listen.run, false);
        for (const voicemodel::File& f : voicemodel::files())
            for (const std::string& name : {std::string(f.name), std::string(f.name) + voicemodel::kPart})
                DeleteFileA((modelsDir() + "\\" + name).c_str());
        LOG_INFO("voice: the models deleted for a download anew");
    }
    g.d = Download{};
    g.done = false;
    g.d.total = voicemodel::totalSize();
    std::string error;
    if (!launch(g.run, Role::Download, "--download --models \"" + modelsDir() + "\"", error)) {
        g.d.error = error;
        LOG_INFO("voice: the models' download did not start - %s", error.c_str());
        return;
    }
    g.d.running = true;
    g_modelsAt = 0;
    LOG_INFO("voice: the models' download started (%llu bytes)", static_cast<unsigned long long>(g.d.total));
}

void cancelDownload() {
    Downloading& g = g_down;
    if (!g.d.running) return;
    end(g.run, true);
    g.d.running = false;
    g.d.error.clear();
    g_modelsAt = 0;
    LOG_INFO("voice: the models' download stopped by the player (%llu of %llu bytes kept for the next one)",
             static_cast<unsigned long long>(g.d.done), static_cast<unsigned long long>(g.d.total));
}

std::string check(const std::string& wav, const std::string& language) {
    if (!cpuOk()) return "a 32-bit Windows, or the processor has no AVX2/FMA/F16C/BMI2";
    if (!modelsReady()) return "the models are not downloaded";
    const bool own = wav.empty();  // 3.0.26-beta.17: uaro-voice.exe's own clip
    if (!own && !fileExists(wav)) return "no file " + wav;
    Run r;
    std::string error;
    const std::string args = (own ? std::string("--selftest") : "--file \"" + wav + "\"") + " --models \"" +
                             modelsDir() + "\" --language " + leaned(language);
    if (!launch(r, Role::Check, args, error)) return error;
    end(r, false);  // its input closed: it ends when the file is done; its lines come to tick() meanwhile
    LOG_INFO("voice: check started on %s (%s)", own ? "the built-in clip" : wav.c_str(), leaned(language).c_str());
    return "";
}

}  // namespace uagfx::win::voice
