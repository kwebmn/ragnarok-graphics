#include "win/shared_files.hpp"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <utility>

#include "core/layout.hpp"
#include "core/shared_files.hpp"
#include "win/code_page.hpp"
#include "win/paths.hpp"

namespace uagfx::win::sharedfiles {
namespace {

struct Seen {
    ULONGLONG at = 0;
    std::vector<std::string> names;
};
std::map<std::string, Seen>& seen() {
    static std::map<std::string, Seen> s;
    return s;
}

std::string folderA(const char* folder) { return layout::join(gameDir(), folder); }
std::wstring pathOf(const char* folder, const std::string& name) {
    return widened(folderA(folder), CP_ACP) + L"\\" + widened(name, CP_UTF8);
}

}  // namespace

std::vector<std::string> list(const char* folder) {
    Seen& s = seen()[folder];
    const ULONGLONG now = GetTickCount64();
    if (s.at && now - s.at < 2000) return s.names;
    s.at = now;
    std::vector<std::pair<uint64_t, std::string>> found;
    WIN32_FIND_DATAW d{};
    HANDLE h = FindFirstFileW((widened(folderA(folder), CP_ACP) + L"\\*.txt").c_str(), &d);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            const std::string name = utf8Of(d.cFileName);
            if (!uagfx::sharedfiles::ownTxt(name)) continue;  // «*.txt» finds «*.txtx» too
            found.emplace_back(uint64_t(d.ftLastWriteTime.dwHighDateTime) << 32 | d.ftLastWriteTime.dwLowDateTime,
                               name);
        } while (FindNextFileW(h, &d));
        FindClose(h);
    }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    s.names.clear();
    for (size_t i = 0; i < found.size() && i < 12; ++i) s.names.push_back(found[i].second);
    return s.names;
}

bool write(const char* folder, const std::string& name, const std::string& text) {
    if (!uagfx::sharedfiles::ownTxt(name)) return false;
    makeFolders(folderA(folder));
    const std::wstring path = pathOf(folder, name), part = path + L".part";
    HANDLE f = CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD put = 0;
    const bool ok = WriteFile(f, text.data(), DWORD(text.size()), &put, nullptr) && put == text.size();
    CloseHandle(f);
    seen()[folder].at = 0;  // listed anew: the file first
    if (ok && MoveFileExW(part.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) return true;
    DeleteFileW(part.c_str());
    return false;
}

bool read(const char* folder, const std::string& name, std::string& text) {
    text.clear();
    if (!uagfx::sharedfiles::ownTxt(name)) return false;
    HANDLE f = CreateFileW(pathOf(folder, name).c_str(), GENERIC_READ,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    bool ok = GetFileSizeEx(f, &size) && size.QuadPart < (1 << 16);  // a theme, a layout: a few hundred bytes
    if (ok) {
        text.assign(size_t(size.QuadPart), '\0');
        DWORD got = 0;
        ok = text.empty() || (ReadFile(f, &text[0], DWORD(text.size()), &got, nullptr) && got == text.size());
    }
    CloseHandle(f);
    if (!ok) text.clear();
    return ok;
}

}  // namespace uagfx::win::sharedfiles
