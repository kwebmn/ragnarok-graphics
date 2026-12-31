#include "win/mcp_server.hpp"

#include <winsock2.h>
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "core/mcp.hpp"
#include "core/shot_spec.hpp"
#include "core/version.hpp"
#include "win/locks.hpp"
#include "win/log.hpp"
#include "win/mcp_input.hpp"
#include "win/threads.hpp"

namespace uagfx::win::mcpwin {
namespace {

using SocketFn = SOCKET(WSAAPI*)(int, int, int);
using BindFn = int(WSAAPI*)(SOCKET, const sockaddr*, int);
using ListenFn = int(WSAAPI*)(SOCKET, int);
using AcceptFn = SOCKET(WSAAPI*)(SOCKET, sockaddr*, int*);
using RecvFn = int(WSAAPI*)(SOCKET, char*, int, int);
using SendFn = int(WSAAPI*)(SOCKET, const char*, int, int);
using CloseFn = int(WSAAPI*)(SOCKET);
using SelectFn = int(WSAAPI*)(int, fd_set*, fd_set*, fd_set*, const timeval*);
using SetOptFn = int(WSAAPI*)(SOCKET, int, int, const char*, int);
using StartupFn = int(WSAAPI*)(WORD, LPWSADATA);
using ErrorFn = int(WSAAPI*)();

// The game's own ws2_32 (it imports it; the driver must not)
struct Calls {
    SocketFn socket = nullptr;
    BindFn bind = nullptr;
    ListenFn listen = nullptr;
    AcceptFn accept = nullptr;
    RecvFn recv = nullptr;
    SendFn send = nullptr;
    CloseFn closesocket = nullptr;
    SelectFn select = nullptr;
    SetOptFn setsockopt = nullptr;
    StartupFn startup = nullptr;
    ErrorFn lastError = nullptr;
    bool ok() const {
        return socket && bind && listen && accept && recv && send && closesocket && select && setsockopt && startup &&
               lastError;
    }
};

Calls calls() {
    Calls c;
    const HMODULE ws = GetModuleHandleW(L"ws2_32.dll");
    if (!ws) return c;
    const auto get = [&](const char* name) { return reinterpret_cast<void*>(GetProcAddress(ws, name)); };
    c.socket = reinterpret_cast<SocketFn>(get("socket"));
    c.bind = reinterpret_cast<BindFn>(get("bind"));
    c.listen = reinterpret_cast<ListenFn>(get("listen"));
    c.accept = reinterpret_cast<AcceptFn>(get("accept"));
    c.recv = reinterpret_cast<RecvFn>(get("recv"));
    c.send = reinterpret_cast<SendFn>(get("send"));
    c.closesocket = reinterpret_cast<CloseFn>(get("closesocket"));
    c.select = reinterpret_cast<SelectFn>(get("select"));
    c.setsockopt = reinterpret_cast<SetOptFn>(get("setsockopt"));
    c.startup = reinterpret_cast<StartupFn>(get("WSAStartup"));
    c.lastError = reinterpret_cast<ErrorFn>(get("WSAGetLastError"));
    return c;
}

// The call the server thread waits on; one at a time (one connection at a time). `seq` tells a late answer from a
// newer call's
enum class State : int { None, Waiting, ShotAsked, ShotSent, Done };
struct Job {
    uint64_t seq = 0;
    std::string tool;
    std::string args;  // its arguments, JSON
    State state = State::None;
    mcp::CallResult result;
    int width = 1280;  // a screenshot's
    std::string shotFile;
    ULONGLONG at = 0;
    // 3.0.24-beta.104 (the owner: «когда двигаешься то трава мигает»): `frames` - so many frames in a row, a file each
    int count = 0;
    std::vector<std::string> files;
    std::vector<double> times;     // 3.0.28-beta.4: when each was drawn (ms)
    // 3.0.24-beta.121 (the owner: «трава всеще мигает. заходи проверяй»): `crop` - that part at the picture's own size
    bool crop = false;
    float cropX = 0, cropY = 0, cropW = 1, cropH = 1;
};

constexpr DWORD kAnswerMs = 10000, kShotAnswerMs = 15000;
constexpr ULONGLONG kShotWaitMs = 12000, kRetryMs = 10000;
constexpr const char* kShotName = "\\uaro-graphics\\mcp-shot.png";

SRWLOCK g_lock = SRWLOCK_INIT;  // the job (MinGW here has no std::mutex)
Job g_job;
uint64_t g_seq = 0;
HANDLE g_done = nullptr;  // set when the job is answered
HANDLE g_thread = nullptr;
std::atomic<bool> g_stopping{false};
int g_port = 0;
std::string g_gameDir;
ULONGLONG g_failedAt = 0;
Seen g_seen;  // 3.0.22-beta.35: the last frame's

bool wholePng(const std::string& file) {
    FILE* f = std::fopen(file.c_str(), "rb");
    if (!f) return false;
    unsigned char head[8] = {}, tail[12] = {};
    bool ok = std::fread(head, 1, 8, f) == 8 && std::memcmp(head, "\x89PNG", 4) == 0 &&
              std::fseek(f, -12, SEEK_END) == 0 && std::fread(tail, 1, 12, f) == 12 &&
              std::memcmp(tail + 4, "IEND", 4) == 0;
    std::fclose(f);
    return ok;
}

std::string fileBytes(const std::string& file) {
    std::string out;
    FILE* f = std::fopen(file.c_str(), "rb");
    if (!f) return out;
    char buf[65536];
    size_t n = 0;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out.append(buf, n);
    std::fclose(f);
    return out;
}

mcp::CallResult failure(const std::string& text) {
    mcp::CallResult r;
    r.isError = true;
    r.content.push_back(mcp::Content::textOf(text));
    return r;
}

// The server thread's side of a tool: the game's thread asked, its answer waited for
// 3.0.22-beta.41: the driver's log's last lines, read here (its last megabyte, shared with the writer)
mcp::CallResult logLines(const json::Value& args) {
    // 3.0.24-beta.34: the renderer's and the pad's logs beside it (`file`), the lines since a moment (`since`)
    const std::string file = args.has("file") ? args["file"].asString() : std::string("graphics");
    const std::string path = wlog::path().empty() ? std::string() : mcp::logNamed(wlog::path(), file);
    if (path.empty()) return failure("no log file now");
    const HANDLE f = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                 nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return failure("the log could not be read");
    LARGE_INTEGER size{};
    GetFileSizeEx(f, &size);
    const LONGLONG want = std::min<LONGLONG>(size.QuadPart, LONGLONG(1) << 20);
    LARGE_INTEGER at{};
    at.QuadPart = size.QuadPart - want;
    SetFilePointerEx(f, at, nullptr, FILE_BEGIN);
    std::string text(size_t(want), '\0');
    DWORD got = 0;
    if (want > 0) ReadFile(f, &text[0], DWORD(want), &got, nullptr);
    CloseHandle(f);
    text.resize(got);
    const std::string out =
        mcp::tailLines(text, size_t(args["lines"].asInt(60)), args["match"].asString(), args["since"].asString());
    mcp::CallResult r;
    r.content.push_back(mcp::Content::textOf(out.empty() ? "(no such lines in the log's last megabyte)" : out));
    return r;
}

mcp::CallResult onGame(const std::string& tool, const json::Value& args) {
    if (tool == "log") return logLines(args);  // 3.0.22-beta.41: here - the game's frames untouched
    if (tool == "key" || tool == "click" || tool == "hover" || tool == "drag" || tool == "wheel" ||
        tool == "type" || tool == "pad") {  // frames go on
        Seen seen;
        {
            const Held held(g_lock);
            seen = g_seen;
        }
        const mcpinput::Game g{seen.window, seen.gameWidth, seen.gameHeight};
        if (tool == "click")
            return mcpinput::click(g, args["x"].asNumber(), args["y"].asNumber(), int(args["width"].asInt()),
                                   args["button"].asString() == "right", args["double"].asBool(false),
                                   args["shift"].asBool(false));  // 3.0.26-beta.10
        if (tool == "pad") {  // 3.0.27-beta.86
            uint16_t buttons = 0;
            std::string wrong;
            mcp::padButtons(args["buttons"].asString(), buttons, wrong);  // checked already
            return mcpinput::pad(g, buttons, int(args["times"].asInt(1)), int(args["hold"].asInt(80)),
                                 args["buttons"].asString());
        }
        if (tool == "type")  // 3.0.24-beta.53
            return mcpinput::type(g, args["text"].asString(), seen.codePage);
        if (tool == "wheel")  // 3.0.24-beta.48
            return mcpinput::wheel(g, args["x"].asNumber(), args["y"].asNumber(), int(args["width"].asInt()),
                                   int(args["notches"].asInt()), args["ctrl"].asBool(false));
        if (tool == "drag")  // 3.0.24-beta.46
            return mcpinput::drag(g, args["x"].asNumber(), args["y"].asNumber(), args["x2"].asNumber(),
                                  args["y2"].asNumber(), int(args["width"].asInt()));
        if (tool == "hover")  // 3.0.22-beta.40
            return mcpinput::hover(g, args["x"].asNumber(), args["y"].asNumber(), int(args["width"].asInt()),
                                   int(args["seconds"].asInt(8)));
        mcp::KeyCombo k;
        std::string why;
        mcp::keyCombo(args["keys"].asString(), k, why);  // checked already
        return mcpinput::key(g, k, args["keys"].asString());
    }
    uint64_t seq = 0;
    {
        const Held held(g_lock);
        g_job = Job{};
        g_job.seq = seq = ++g_seq;
        g_job.tool = tool;
        g_job.args = json::dump(args);
        g_job.state = State::Waiting;
        g_job.width = args.has("width") ? int(args["width"].asInt(1280)) : tool == "frames" ? 640 : 1280;
        g_job.count = tool == "frames" ? int(args["count"].asInt(2)) : 0;
        g_job.crop = mcp::cropOf(args, g_job.cropX, g_job.cropY, g_job.cropW, g_job.cropH);
        g_job.at = GetTickCount64();
        ResetEvent(g_done);
    }
    const bool frames = tool == "frames", shot = tool == "screenshot" || frames;
    const DWORD waitMs = frames ? kShotAnswerMs + DWORD(g_job.count) * 1500u : shot ? kShotAnswerMs : kAnswerMs;
    const bool answered = WaitForSingleObject(g_done, waitMs) == WAIT_OBJECT_0;
    Job j;
    {
        const Held held(g_lock);
        if (g_job.seq == seq) j = g_job;
        g_job = Job{};
    }
    if (!answered || j.state != State::Done)
        return failure("the game did not answer in time - a map loading? (10 s; a screenshot 15 s)");
    if (!shot || j.result.isError) return j.result;
    if (frames) {  // 3.0.24-beta.104: the files listed (the watchdog's files tool gets them)
        std::string list;
        for (int n = 1; n <= int(j.files.size()); ++n) list += (n > 1 ? ", " : "") + mcp::framesFile(n);
        mcp::CallResult r;
        r.content.push_back(mcp::Content::textOf(std::to_string(j.files.size()) + " frames in a row, " +
                                                 std::to_string(j.width) + " wide: " + list));
        std::string gaps = "ms from one to the next:";
        for (size_t i = 1; i < j.times.size(); ++i) {
            char one[48];
            std::snprintf(one, sizeof one, " %.1f", j.times[i] - j.times[i - 1]);
            gaps += one;
        }
        r.content.push_back(mcp::Content::textOf(gaps));
        return r;
    }
    const std::string png = fileBytes(j.shotFile);
    if (png.empty()) return failure("the screenshot could not be read");
    mcp::CallResult r;
    r.content.push_back(mcp::Content::imageOf(png, "image/png"));
    r.content.push_back(mcp::Content::textOf("PNG, " + std::to_string(png.size() / 1024) + " KB"));
    return r;
}

void sendAll(const Calls& c, SOCKET s, const std::string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        const int n = c.send(s, data.data() + sent, int(std::min<size_t>(data.size() - sent, 65536)), 0);
        if (n <= 0) return;
        sent += size_t(n);
    }
}

void serveOne(const Calls& c, SOCKET s, int port) {
    std::string data;
    mcp::HttpRequest req;
    int got = 0;
    const ULONGLONG start = GetTickCount64();
    char buf[16384];
    while ((got = mcp::parseHttp(data, req)) == 0 && GetTickCount64() - start < 5000 && !g_stopping) {
        fd_set r{};
        r.fd_count = 1;
        r.fd_array[0] = s;
        const timeval wait{0, 250000};
        if (c.select(0, &r, nullptr, nullptr, &wait) <= 0 || r.fd_count == 0) continue;
        const int n = c.recv(s, buf, sizeof buf, 0);
        if (n <= 0) return;
        data.append(buf, size_t(n));
    }
    std::string answer;
    std::string why;
    static int refusedTold = 0;
    if (got <= 0) {
        answer = mcp::httpResponse(got < 0 ? 413 : 400, "text/plain", "a bad or too long request\n");
    } else if (!mcp::allowed(req, port, why)) {
        if (refusedTold++ < 10) LOG_INFO("mcp: a request refused - %s", why.c_str());
        answer = mcp::httpResponse(403, "text/plain", why + "\n");
    } else if (req.path == "/mcp" || req.path.rfind("/mcp?", 0) == 0) {
        if (req.method != "POST") {
            answer = mcp::httpResponse(405, "text/plain", "POST /mcp - one JSON-RPC message a request\n");
        } else {
            const std::string out = mcp::handle(req.body, &onGame, kVersion);
            answer = out.empty() ? mcp::httpResponse(202, "", "") : mcp::httpResponse(200, "application/json", out);
        }
    } else if (req.method == "GET" && req.path == "/") {
        answer =
            mcp::httpResponse(200, "text/plain", std::string("uaRO Graphics ") + kVersion + " - MCP at POST /mcp\n");
    } else {
        answer = mcp::httpResponse(404, "text/plain", "MCP at POST /mcp\n");
    }
    sendAll(c, s, answer);
}

DWORD WINAPI serve(void* p) {
    const int port = int(reinterpret_cast<intptr_t>(p));
    const Calls c = calls();
    if (!c.ok()) {
        LOG_INFO("mcp: the game's Winsock not there - not listening");
        return 1;
    }
    WSADATA wsa{};
    c.startup(MAKEWORD(2, 2), &wsa);
    const SOCKET l = c.socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (l == INVALID_SOCKET) {
        LOG_INFO("mcp: no socket (error %d) - not listening", c.lastError());
        return 1;
    }
    const BOOL exclusive = TRUE;
    c.setsockopt(l, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&exclusive), sizeof exclusive);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = uint16_t((port >> 8 & 0xFF) | (port & 0xFF) << 8);  // network order
    a.sin_addr.s_addr = 0x0100007Fu;                                  // 127.0.0.1, network order
    if (c.bind(l, reinterpret_cast<const sockaddr*>(&a), sizeof a) != 0 || c.listen(l, 4) != 0) {
        LOG_INFO("mcp: 127.0.0.1:%d not taken (error %d) - another program there? [mcp] port", port, c.lastError());
        c.closesocket(l);
        return 1;
    }
    LOG_INFO("mcp: listening on 127.0.0.1:%d - POST /mcp ([mcp] enabled)", port);
    while (!g_stopping) {
        fd_set r{};
        r.fd_count = 1;
        r.fd_array[0] = l;
        const timeval wait{0, 250000};
        if (c.select(0, &r, nullptr, nullptr, &wait) <= 0 || r.fd_count == 0) continue;
        const SOCKET s = c.accept(l, nullptr, nullptr);
        if (s == INVALID_SOCKET) continue;
        win::attempt("MCP server", [&] { serveOne(c, s, port); });
        c.closesocket(s);
    }
    c.closesocket(l);
    LOG_INFO("mcp: 127.0.0.1:%d closed", port);
    return 0;
}

void ended() {
    CloseHandle(g_thread);
    g_thread = nullptr;
    g_stopping = false;
}

void stopThread() {
    if (!g_thread || g_stopping) return;
    {
        const Held held(g_lock);  // a call waiting: answered now, so the thread can end
        if (g_job.state != State::None && g_job.state != State::Done) {
            g_job.result = failure("the MCP server was turned off");
            g_job.state = State::Done;
            SetEvent(g_done);
        }
    }
    g_stopping = true;
    // 3.0.29-beta.47: one still in a call after that ends when it is out of it, and frame() sees it then; no other is
    // begun meanwhile (the old one, told to go on, served beside the new one)
    if (WaitForSingleObject(g_thread, 3000) == WAIT_OBJECT_0) ended();
}

}  // namespace

void frame(bool enabled, int port, const std::string& gameDir, const Seen& seen, const RunFn& run) {
    if (!g_done) g_done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_done) return;
    const bool want = enabled && port >= 1024 && port <= 65535;
    if (g_thread && WaitForSingleObject(g_thread, 0) == WAIT_OBJECT_0) {  // ended by itself: the port not taken
        DWORD code = 0;
        GetExitCodeThread(g_thread, &code);
        ended();
        if (code != 0) g_failedAt = GetTickCount64();
    }
    if (g_thread && (!want || port != g_port)) stopThread();
    if (want && !g_thread && (g_failedAt == 0 || GetTickCount64() - g_failedAt >= kRetryMs || port != g_port)) {
        {
            const Held held(g_lock);
            g_gameDir = gameDir;
        }
        g_port = port;
        g_failedAt = 0;
        g_thread = win::startThread("MCP server", &serve, reinterpret_cast<void*>(intptr_t(port)));
    }
    // the call waiting
    std::string tool, args;
    uint64_t seq = 0;
    static ULONGLONG shownAt = 0;  // the last present with a picture (this thread's alone)
    const ULONGLONG now = GetTickCount64();
    if (seen.shown) shownAt = now;
    const mcp::Shot shot = mcp::shotAt(seen.shown, seen.minimised, now - shownAt);
    {
        const Held held(g_lock);
        Job& j = g_job;
        g_seen = seen;
        const bool shotTool = j.tool == "screenshot" || j.tool == "frames";  // 3.0.24-beta.104: frames too
        const bool shotWaits = shotTool && (j.state == State::Waiting || j.state == State::ShotAsked);
        if (shotWaits && shot != mcp::Shot::Taken) {  // 3.0.22-beta.35: no picture made - said at once
            j.result = failure(mcp::shotRefused(shot));
            j.state = State::Done;
            SetEvent(g_done);
        } else if (j.state == State::Waiting && shotTool) {
            j.state = State::ShotAsked;  // shotWanted puts it into this frame's present, or the next one
        } else if (j.state == State::Waiting) {
            tool = j.tool;
            args = j.args;
            seq = j.seq;
            j.state = State::None;  // taken: run below, out of the lock
        } else if (j.state == State::ShotSent) {
            bool whole = wholePng(j.shotFile);
            for (const std::string& f : j.files) whole = whole && wholePng(f);  // 3.0.24-beta.104: each of them
            if (whole) {
                j.state = State::Done;
                SetEvent(g_done);
            } else if (GetTickCount64() - j.at > kShotWaitMs) {
                j.result = failure("the screenshot was not written - the game's window must be shown");
                j.state = State::Done;
                SetEvent(g_done);
            }
        }
    }
    if (tool.empty()) return;
    json::Value a;
    std::string error;
    json::parse(args, a, error);
    LOG_INFO("mcp: %s %s", tool.c_str(), args.size() > 300 ? (args.substr(0, 300) + "...").c_str() : args.c_str());
    mcp::CallResult r = run(tool, a);
    const Held held(g_lock);
    if (g_job.seq != seq) return;  // waited too long: nobody asks any more
    g_job.result = std::move(r);
    g_job.state = State::Done;
    SetEvent(g_done);
}

std::string shotWanted(int pictureWidth) {
    const Held held(g_lock);
    if (g_job.state != State::ShotAsked || g_gameDir.empty()) return "";
    const bool frames = g_job.tool == "frames";  // 3.0.24-beta.104: a file each frame till so many are asked
    const std::string file = frames ? g_gameDir + "\\uaro-graphics\\" + mcp::framesFile(int(g_job.files.size()) + 1)
                                    : g_gameDir + kShotName;
    DeleteFileA(file.c_str());
    const int want = std::clamp(g_job.width, 320, 1920);
    const int n = std::clamp(pictureWidth > 0 ? int(std::ceil(double(pictureWidth) / double(want))) : 1, 1, 8);
    g_job.shotFile = file;
    if (frames) {
        LARGE_INTEGER now, f;
        QueryPerformanceCounter(&now);
        QueryPerformanceFrequency(&f);
        g_job.files.push_back(file);
        g_job.times.push_back(double(now.QuadPart) * 1000.0 / double(f.QuadPart));
    }
    if (!frames || int(g_job.files.size()) >= g_job.count) g_job.state = State::ShotSent;
    g_job.at = GetTickCount64();
    if (g_job.crop) return shotspec::withCrop(file, g_job.cropX, g_job.cropY, g_job.cropW, g_job.cropH);
    return n > 1 ? file + "|/" + std::to_string(n) : file;
}

void stop() { stopThread(); }

}  // namespace uagfx::win::mcpwin
