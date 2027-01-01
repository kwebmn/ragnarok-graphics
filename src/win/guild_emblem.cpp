#include "win/guild_emblem.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>

#include "core/hash64.hpp"
#include "win/code_page.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"

namespace uagfx::win {
namespace {

namespace gc = uagfx::guildcard;

constexpr uint64_t kAgainMs = 3000;
constexpr uint64_t kMostBytes = 64 * 1024;  // an emblem's BMP is 2.4 KB: the game's thread never held up by another
constexpr size_t kMostFiles = 60;

int pixels(float at1, float scale, int least) { return std::max(least, int(std::lround(at1 * scale))); }

uint64_t sizeOf(const WIN32_FIND_DATAW& f) { return uint64_t(f.nFileSizeHigh) << 32 | f.nFileSizeLow; }

template <class F>
void eachFile(const std::wstring& pattern, const F& f) {  // f(file) true: enough
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW(pattern.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f(fd)) break;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

std::string bytesOf(const std::wstring& path, uint64_t size) {
    if (!size || size > kMostBytes) return {};
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0,
                           nullptr);
    if (f == INVALID_HANDLE_VALUE) return {};
    std::string out(size_t(size), '\0');
    DWORD got = 0;
    out.resize(ReadFile(f, out.data(), DWORD(out.size()), &got, nullptr) ? got : 0);
    CloseHandle(f);
    return out;
}

panel::Picture pictureOf(const std::string& bytes, int side) {
    panel::Picture p;
    std::vector<uint32_t> px = gc::emblemPixels(bytes, side);
    if (!px.empty()) p.width = p.height = side, p.px = std::move(px);
    return p;
}

}  // namespace

uint64_t GuildEmblem::stamp() const { return Key64().all(of_, head_.width).value(); }

void GuildEmblem::read(uint32_t guild, uint32_t emblem, float scale) {
    if (!guild) return;
    const int side = pixels(28, scale, 8);
    const uint64_t want = Key64().all(guild, emblem, side).value(), now = GetTickCount64();
    const bool again = want == of_;
    if (again && (head_.width > 0 || now - at_ < kAgainMs)) return;
    of_ = want, at_ = now;
    // <client>\_tmpEmblem\<server>_<guild>_<emblem>.ebm: uaRO.exe's FUN_0063aab0 writes it from the packet 0x0152; the
    // server's name is the session's, so the newest of any
    const std::wstring folder = widened(gameDir(), CP_ACP) + L"\\_tmpEmblem\\";
    WIN32_FIND_DATAW newest{};
    eachFile(folder + L"*_" + std::to_wstring(guild) + L'_' + std::to_wstring(emblem) + L".ebm",
             [&newest](const WIN32_FIND_DATAW& f) {
                 if (CompareFileTime(&f.ftLastWriteTime, &newest.ftLastWriteTime) > 0) newest = f;
                 return false;
             });
    const std::wstring name = newest.cFileName;
    const std::string bytes = name.empty() ? std::string() : bytesOf(folder + name, sizeOf(newest));
    head_ = pictureOf(bytes, side), large_ = pictureOf(bytes, pixels(48, scale, 16));
    if (again && head_.width <= 0) return;
    LOG_INFO("guild: emblem %u of the guild %u - %s", emblem, guild,
             name.empty() ? "no file in _tmpEmblem yet (looked for again every 3 s)"
             : head_.width > 0
                 ? ("_tmpEmblem\\" + utf8Of(name)).c_str()
                 : ("_tmpEmblem\\" + utf8Of(name) + " not an emblem (" + std::to_string(bytes.size()) + " bytes)")
                       .c_str());
}

std::string emblemFolder() { return gameDir() + "\\emblem"; }

void EmblemFolder::read(float scale) {
    const uint64_t now = GetTickCount64();
    if (at_ && now - at_ < kAgainMs) return;
    at_ = now;
    const int side = pixels(24, scale, 16);
    const std::wstring folder = widened(emblemFolder(), CP_ACP) + L"\\";
    std::vector<WIN32_FIND_DATAW> found;
    Key64 key;
    key.add(side);
    eachFile(folder + L"*.bmp", [&](const WIN32_FIND_DATAW& f) {
        found.push_back(f);
        key.all(utf8Of(f.cFileName), sizeOf(f), f.ftLastWriteTime.dwLowDateTime);
        return found.size() >= kMostFiles;
    });
    if (key.value() == files_) return;
    files_ = key.value();
    std::sort(found.begin(), found.end(), [](const WIN32_FIND_DATAW& a, const WIN32_FIND_DATAW& b) {
        return _wcsicmp(a.cFileName, b.cFileName) < 0;
    });
    files.clear(), shown.clear();
    for (const WIN32_FIND_DATAW& f : found) {
        Shown s;
        s.bytes = bytesOf(folder + f.cFileName, sizeOf(f));
        s.picture = pictureOf(s.bytes, side);
        files.push_back(gc::emblemFile(utf8Of(f.cFileName), s.bytes));
        if (sizeOf(f) > kMostBytes) files.back().width = files.back().height = -1;  // not read: «завеликий файл»
        shown.push_back(std::move(s));
    }
    LOG_INFO("guild: the emblem folder - %d pictures, %d of them 24 x 24 within the server's 2000 bytes",
             int(files.size()),
             int(std::count_if(files.begin(), files.end(), [](const gc::EmblemFile& e) { return e.fits(); })));
}

}  // namespace uagfx::win
