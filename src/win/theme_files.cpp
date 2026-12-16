#include "win/theme_files.hpp"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <utility>

#include "core/layout.hpp"
#include "core/settings/ini_edit.hpp"
#include "core/theme_colours.hpp"
#include "win/code_page.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"

namespace uagfx::win::themefiles {
namespace {

struct Seen {
    ULONGLONG at = 0;
    std::vector<std::string> names;
};
Seen& seen() {
    static Seen s;
    return s;
}

std::string folderA() { return layout::join(gameDir(), layout::kUiThemes); }
// the folder by Windows' wide names (the game's folder in the system's code page; a file's name may be any letters)
std::wstring pathOf(const std::string& name) { return widened(folderA(), CP_ACP) + L"\\" + widened(name, CP_UTF8); }

bool readWide(const std::wstring& path, std::string& out) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    bool ok = GetFileSizeEx(f, &size) && size.QuadPart < (1 << 16);  // a theme is a few hundred bytes
    if (ok) {
        out.assign(size_t(size.QuadPart), '\0');
        DWORD got = 0;
        ok = out.empty() || (ReadFile(f, &out[0], DWORD(out.size()), &got, nullptr) && got == out.size());
    }
    CloseHandle(f);
    return ok;
}

bool writeWide(const std::wstring& path, const std::string& text) {
    const std::wstring part = path + L".part";
    HANDLE f = CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD put = 0;
    const bool ok = WriteFile(f, text.data(), DWORD(text.size()), &put, nullptr) && put == text.size();
    CloseHandle(f);
    if (ok && MoveFileExW(part.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) return true;
    DeleteFileW(part.c_str());
    return false;
}

}  // namespace

std::vector<std::string> list() {
    Seen& s = seen();
    const ULONGLONG now = GetTickCount64();
    if (s.at && now - s.at < 2000) return s.names;
    s.at = now;
    std::vector<std::pair<uint64_t, std::string>> found;
    WIN32_FIND_DATAW d{};
    HANDLE h = FindFirstFileW((widened(folderA(), CP_ACP) + L"\\*.txt").c_str(), &d);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            const std::string name = utf8Of(d.cFileName);
            if (!themecolours::themeFile(name)) continue;  // «*.txt» finds «*.txtx» too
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

std::string save(const std::string& iniPath, const Config& c) {
    themecolours::File f;
    f.tone = c.uiTheme == "light" ? "light" : "dark";
    f.accent = c.uiAccent;
    if (c.uiAccent == "own") f.accentColour = c.uiAccentColour;
    if (c.ownColours) f.own = c.uiColours;  // the colours kept while they are off are not worn: not the look
    SYSTEMTIME t{};
    GetLocalTime(&t);
    const std::string name = themecolours::fileName(t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute);
    makeFolders(folderA());
    if (!writeWide(pathOf(name), themecolours::write(f))) {
        LOG_ERROR("theme: %s could not be written in %s", name.c_str(), layout::kUiThemes);
        return "";
    }
    seen().at = 0;  // the list anew: the file first
    if (!editIniFile(iniPath, {{"interface", "theme_file", name}}))
        LOG_ERROR("settings: uaro-graphics.ini could not be written");
    LOG_INFO("theme: saved to %s\\%s", layout::kUiThemes, name.c_str());
    return name;
}

bool take(const std::string& iniPath, const std::string& name, std::string& bad) {
    bad.clear();
    std::string text;
    if (!themecolours::themeFile(name) || !readWide(pathOf(name), text)) {
        LOG_ERROR("theme: %s could not be read", name.c_str());
        return false;
    }
    themecolours::File f;
    themecolours::read(text, f, bad);
    std::vector<settings::IniEdit> edits;
    for (const auto& [key, value] : themecolours::editsOf(f)) edits.push_back({"interface", key, value});
    edits.push_back({"interface", "theme_file", name});
    if (!editIniFile(iniPath, edits)) {
        LOG_ERROR("settings: uaro-graphics.ini could not be written");
        return false;
    }
    LOG_INFO("theme: %s taken (%s, accent %s)%s%s", name.c_str(), f.tone.c_str(), f.accent.c_str(),
             bad.empty() ? "" : " - a line not understood: ", bad.c_str());
    return true;
}

}  // namespace uagfx::win::themefiles
