#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "core/json.hpp"

namespace uagfx::mcp {

// 3.0.22-beta.32 (the owner 20.11: «мсп сервер, через который можно было бы управлять клиентом и записывать видео»,
// «чтобы ты мог ходить и делать правильные сцены», «пускай будет мсп у всех»; docs/superpowers/specs/
// 2026-11-20-mcp-design.md): the client's MCP server - streamable HTTP's POST /mcp, one JSON-RPC 2.0 message a
// request and one JSON answer, on 127.0.0.1 alone ([mcp] enabled, port). This part has no Windows: the request read,
// the checks against web pages, the JSON-RPC, the tools' list and their arguments; win/mcp_server runs the game's side.
constexpr int kDefaultPort = 8770;
constexpr size_t kMostRequest = size_t(1) << 20;  // a request's head and body, a megabyte at most
constexpr const char* kLatestVersion = "2025-06-18";

struct HttpRequest {
    std::string method, path;
    std::vector<std::pair<std::string, std::string>> headers;  // the names in small letters
    std::string body;
    std::string header(const std::string& lowerName) const;  // "" none
};
// A request as far as it came: 0 more bytes needed; its whole length in `data` (read into `out`); below 0 a bad one
// (no head line, a length past kMostRequest)
int parseHttp(const std::string& data, HttpRequest& out);
// Refused (an answer 403 with `why`) - an Origin header (a web page in the player's browser), a Host other than
// 127.0.0.1 or localhost (a name of the web pointed at 127.0.0.1)
bool allowed(const HttpRequest& r, int port, std::string& why);
// An answer: the status line, Content-Type (none when ""), Content-Length, Connection: close, the body
std::string httpResponse(int status, const std::string& contentType, const std::string& body);

struct Tool {
    const char* name;
    const char* description;  // for the AI that calls it
    const char* inputSchema;  // JSON Schema, as text
};
const std::vector<Tool>& tools();
// The arguments' check before the game is asked: "" right, else what is wrong
std::string checkArgs(const std::string& tool, const json::Value& args);
bool keyStart(const std::string& s);   // a settings key's start: a-z, 0-9, «_», «.», 40 letters at most, none too
bool clockTime(const std::string& s);  // «hh:mm», «hh:mm:ss», «hh:mm:ss.m» to «.mmm»
// 3.0.24-beta.104 (the owner: «когда двигаешься то трава мигает»): the `frames` tool's n-th frame (1 first), the
// game folder's uaro-graphics\ inside - logs\frames-NN.png
std::string framesFile(int n);
// 3.0.24-beta.121 (the owner: «трава всеще мигает. заходи проверяй» - a 2244-wide window came back half its size):
// a screenshot's or the frames' `crop` [x, y, w, h], shares of the picture (checked by checkArgs) - false: none
bool cropOf(const json::Value& args, float& x, float& y, float& w, float& h);

// 3.0.27-beta.80 (F193): what a screenshot asked for comes to at one of the game's frames. Behind another window the
// frames are its presents, which make pictures as ever, and a timer's between them, which makes none: the timer's
// answered every other one with «minimised».
enum class Shot : uint8_t {
    Taken,      // a present makes it - this one or the next
    Minimised,  // no picture is made
    Behind,     // another window in front, and the game draws nothing there (a full screen's)
};
constexpr uint64_t kShotPauseMs = 1000;  // no present for so long: none is to be waited for
// `shown`: the frame is a present with a picture; `sinceShownMs` since the last of them
Shot shotAt(bool shown, bool minimised, uint64_t sinceShownMs);
std::string shotRefused(Shot shot);  // what the asking side is told; "" taken

// 3.0.22-beta.35: a key with its modifiers as `key` takes it - "alt+e", "ctrl+shift+v", "enter", "f12", "up"
struct KeyCombo {
    bool ctrl = false, shift = false, alt = false;
    int vk = 0;             // Windows' virtual key
    bool extended = false;  // the arrows, Insert, Delete, Home, End, Page Up and Down
};
bool keyCombo(const std::string& text, KeyCombo& out, std::string& why);
// 3.0.27-beta.86: a controller's buttons as `pad` takes them, by Xbox's names - "a", "down", "lb+y" (uapad::PadButton)
bool padButtons(const std::string& text, uint16_t& out, std::string& why);
// 3.0.22-beta.35: a click's place in the game's window (its client pixels) from a place of a screenshot `width`
// wide - the window's picture made smaller; false past the picture
bool clickPlace(double x, double y, int width, int clientW, int clientH, int& outX, int& outY);
// 3.0.22-beta.37: a key message's lParam as Windows makes it - one repeat, the scan code, the extended key, Alt held
// (bit 29); a let go's previous state and transition bits
uint32_t keyMessageBits(int scan, bool extended, bool alt, bool up);
// 3.0.22-beta.41: a log's last `n` lines (those with `match` in them, letters' size aside; "" all), joined by \n
// 3.0.24-beta.34: `since` ("hh:mm:ss[.mmm]", "" all): the lines from that moment (a line with no time of its own goes
// with the one before)
std::string tailLines(const std::string& text, size_t n, const std::string& match, const std::string& since = "");
// 3.0.24-beta.34: the log `file` (graphics, render64, pad) beside the driver's own (its slot's -N kept)
std::string logNamed(const std::string& driverLog, const std::string& file);

// What a tool answers: a text or an image (its bytes, sent as base64)
struct Content {
    std::string type;  // "text" or "image"
    std::string text;
    std::string bytes;
    std::string mime;
    static Content textOf(std::string t);
    static Content imageOf(std::string bytes, std::string mime);
};
struct CallResult {
    std::vector<Content> content;
    bool isError = false;
};
CallResult said(const std::string& text, bool error = false);  // an answer of words alone
// A tool's call, the arguments already checked (win/mcp_server: on the game's thread)
using CallFn = std::function<CallResult(const std::string& tool, const json::Value& args)>;

// One JSON-RPC message -> its answer's JSON; "" for a notification (HTTP 202 then). `version` - the client's own
std::string handle(const std::string& body, const CallFn& call, const std::string& version);
// 3.0.24-beta.35 (core/mcp_watch, the settings app's watchdog): a server of its own tools - its name, its words to the
// AI, its tools and their arguments' check; handle() above is the game's
struct Catalog {
    const char* name;
    const char* title;
    const char* instructions;
    const std::vector<Tool>* tools;
    std::string (*check)(const std::string& tool, const json::Value& args);
};
const Catalog& gameCatalog();
std::string handle(const std::string& body, const CallFn& call, const std::string& version, const Catalog& c);

}  // namespace uagfx::mcp
