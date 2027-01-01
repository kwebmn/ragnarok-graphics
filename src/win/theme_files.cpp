#include "win/theme_files.hpp"

#include <windows.h>

#include "core/config.hpp"
#include "core/layout.hpp"
#include "core/settings/ini_edit.hpp"
#include "core/theme_colours.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/shared_files.hpp"

namespace uagfx::win::themefiles {

std::vector<std::string> list() { return sharedfiles::list(layout::kUiThemes); }

std::string save(const std::string& iniPath, const Config& c) {
    themecolours::File f;
    f.tone = c.uiTheme == "light" ? "light" : "dark";
    f.accent = c.uiAccent;
    if (c.uiAccent == "own") f.accentColour = c.uiAccentColour;
    if (c.ownColours) f.own = c.uiColours;  // the colours kept while they are off are not worn: not the look
    SYSTEMTIME t{};
    GetLocalTime(&t);
    const std::string name = themecolours::fileName(t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute);
    if (!sharedfiles::write(layout::kUiThemes, name, themecolours::write(f))) {
        LOG_ERROR("theme: %s could not be written in %s", name.c_str(), layout::kUiThemes);
        return "";
    }
    if (!editIniFile(iniPath, {{"interface", "theme_file", name}}))
        LOG_ERROR("settings: uaro-graphics.ini could not be written");
    LOG_INFO("theme: saved to %s\\%s", layout::kUiThemes, name.c_str());
    return name;
}

bool take(const std::string& iniPath, const std::string& name, std::string& bad) {
    bad.clear();
    std::string text;
    if (!sharedfiles::read(layout::kUiThemes, name, text)) {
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
