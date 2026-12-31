// 2.10: the installer (app/installer) over the stand-ins of tests/fake_windows.cpp - no .bat does this any more.
#include <cwctype>
#include <map>
#include <set>
#include <string>

#include "app/files.hpp"
#include "app/installer.hpp"
#include "app/registry.hpp"
#include "app/text.hpp"
#include "core/settings/ini_edit.hpp"
#include "fake_windows.hpp"
#include "test.hpp"

using namespace uagfx;
using app::utf8;

namespace {

const std::wstring kStaged = L"uaro-graphics\\update\\files";

// A file of the client folder, its folders made.
void put(const std::wstring& relative, const std::string& bytes) {
    fake::Windows& w = fake::windows();
    for (size_t at = relative.find(L'\\'); at != std::wstring::npos; at = relative.find(L'\\', at + 1))
        w.folders.insert(fake::path(relative.substr(0, at)));
    w.files[fake::path(relative)] = bytes;
}

std::string at(const std::wstring& relative) {
    const auto it = fake::windows().files.find(fake::path(relative));
    return it == fake::windows().files.end() ? "<none>" : it->second;
}

// A uaRO client: the game and its data.
fake::Windows& client() {
    fake::Windows& w = fake::reset();
    put(L"uaRO.exe", "MZ uaRO");
    put(L"data.grf", "GRF");
    return w;
}

// A package unpacked as runUpdate leaves it: version `v`; `same` keeps the exe and the renderer of 1.0.0.
std::wstring stage(const std::string& v, bool same = false) {
    put(kStaged + L"\\uaro-graphics\\ddraw.dll", "uaRO Graphics ddraw " + v);
    put(kStaged + L"\\uaro-graphics\\uaro-graphics.exe", "uaRO Graphics exe " + (same ? std::string("1.0.0") : v));
    put(kStaged + L"\\uaro-graphics\\uaro-render64.exe", "render64 " + (same ? std::string("1.0.0") : v));
    put(kStaged + L"\\uaro-graphics\\version.txt", v + " build 2026-10-22 18:00\r\n");
    put(kStaged + L"\\install.bat", "rem uaRO Graphics: the older update.bat's way in");
    return fake::path(kStaged);
}

// The client folder but the installer's own work folder.
std::map<std::wstring, std::string> outsideWork() {
    std::map<std::wstring, std::string> out;
    const std::wstring work = fake::path(L"uaro-graphics\\update");
    for (const auto& f : fake::windows().files)
        if (f.first.compare(0, work.size(), work) != 0) out.insert(f);
    return out;
}

// Paths as Windows compares them: in any case.
std::wstring lower(std::wstring s) {
    for (wchar_t& c : s) c = wchar_t(std::towlower(c));
    return s;
}

std::map<std::wstring, std::string> filesAnyCase() {
    std::map<std::wstring, std::string> out;
    for (const auto& f : fake::windows().files) out[lower(f.first)] = f.second;
    return out;
}

std::set<std::wstring> foldersAnyCase() {
    std::set<std::wstring> out;
    for (const std::wstring& d : fake::windows().folders) out.insert(lower(d));
    return out;
}

// A client with dgVoodoo, uaRO Graphics 1.0.0 installed on it and played once.
void installedAndPlayed() {
    put(kStaged + L"\\uaro-graphics\\defaults\\uaro-graphics.ini", "; the template\r\n");
    CHECK(app::installer::putPackage(app::exeFolder(), stage("1.0.0"), false).ok);
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    put(L"uaro-graphics\\logs\\uaro-graphics.log", "a game's log");
    put(L"uaro-graphics\\cache\\pipelines.txt", "pipelines");
    put(L"uaro-graphics\\update.ini", "[release]\r\nformat = 1\r\n");
}

}  // namespace

TEST(installer_puts_a_package_into_a_fresh_folder) {
    client();
    const app::installer::Result r = app::installer::putPackage(app::exeFolder(), stage("1.0.0"), false);
    CHECK(r.ok);
    CHECK_EQ(at(L"ddraw.dll"), std::string("uaRO Graphics ddraw 1.0.0"));
    CHECK_EQ(at(L"uaro-graphics.exe"), std::string("uaRO Graphics exe 1.0.0"));
    CHECK_EQ(at(L"uaro-graphics\\version.txt"), std::string("1.0.0 build 2026-10-22 18:00\r\n"));
    CHECK_EQ(at(L"install.bat"), std::string("<none>"));  // no .bat goes into the folder
    CHECK(!app::installer::canRollBack(app::exeFolder()));
}

TEST(installer_keeps_the_replaced_files_in_previous) {
    client();
    CHECK(app::installer::putPackage(app::exeFolder(), stage("1.0.0"), false).ok);
    CHECK(app::installer::putPackage(app::exeFolder(), stage("2.0.0", true), false).ok);
    CHECK_EQ(at(L"ddraw.dll"), std::string("uaRO Graphics ddraw 2.0.0"));
    CHECK_EQ(at(L"uaro-graphics\\previous\\ddraw.dll"), std::string("uaRO Graphics ddraw 1.0.0"));
    CHECK_EQ(at(L"uaro-graphics\\previous\\uaro-graphics\\ddraw.dll"), std::string("uaRO Graphics ddraw 1.0.0"));
    CHECK_EQ(at(L"uaro-graphics\\previous\\uaro-graphics\\version.txt"),
             std::string("1.0.0 build 2026-10-22 18:00\r\n"));
    CHECK_EQ(at(L"uaro-graphics\\previous\\uaro-graphics.exe"), std::string("<none>"));  // the same in both
    CHECK_EQ(at(L"uaro-graphics\\previous\\uaro-graphics\\uaro-render64.exe"), std::string("<none>"));
    CHECK_EQ(app::installer::previousVersion(app::exeFolder()), std::string("1.0.0"));
}

TEST(installer_undoes_everything_when_a_file_cannot_be_put) {
    fake::Windows& w = client();
    CHECK(app::installer::putPackage(app::exeFolder(), stage("1.0.0"), false).ok);
    CHECK(app::installer::putPackage(app::exeFolder(), stage("2.0.0"), false).ok);
    const std::map<std::wstring, std::string> before = outsideWork();
    w.locked.insert(fake::path(L"uaro-graphics\\uaro-render64.exe"));  // the texture pack being made holds it
    const app::installer::Result r = app::installer::putPackage(app::exeFolder(), stage("3.0.0"), false);
    CHECK(!r.ok);
    CHECK(!r.error.empty());
    CHECK(outsideWork() == before);  // the files of 2.0.0 and the previous 1.0.0, as they were
}

TEST(installer_moves_a_foreign_ddraw_to_dgvoodoo) {
    client();
    put(L"ddraw.dll", "dgVoodoo DDraw");
    CHECK(app::installer::putPackage(app::exeFolder(), stage("1.0.0"), false).ok);
    CHECK_EQ(at(L"uaro-graphics\\dgvoodoo\\DDraw.dll"), std::string("dgVoodoo DDraw"));
    CHECK_EQ(at(L"ddraw.dll"), std::string("uaRO Graphics ddraw 1.0.0"));
    CHECK(!app::installer::canRollBack(app::exeFolder()));  // dgVoodoo's is not a version of ours
}

TEST(installer_rolls_back_to_previous) {
    client();
    CHECK(app::installer::putPackage(app::exeFolder(), stage("1.0.0"), false).ok);
    CHECK(app::installer::putPackage(app::exeFolder(), stage("2.0.0"), false).ok);
    CHECK(app::installer::canRollBack(app::exeFolder()));
    const app::installer::Result r = app::installer::rollBack(app::exeFolder());
    CHECK(r.ok);
    CHECK_EQ(at(L"ddraw.dll"), std::string("uaRO Graphics ddraw 1.0.0"));
    CHECK_EQ(at(L"uaro-graphics.exe"), std::string("uaRO Graphics exe 1.0.0"));
    CHECK_EQ(at(L"uaro-graphics\\version.txt"), std::string("1.0.0 build 2026-10-22 18:00\r\n"));
    CHECK(!app::installer::canRollBack(app::exeFolder()));
}

TEST(installer_keeps_previous_when_nothing_changed_or_on_a_repair) {
    client();
    CHECK(app::installer::putPackage(app::exeFolder(), stage("1.0.0"), false).ok);
    CHECK(app::installer::putPackage(app::exeFolder(), stage("2.0.0"), false).ok);
    CHECK(app::installer::putPackage(app::exeFolder(), stage("2.0.0"), false).ok);  // the same again
    CHECK_EQ(app::installer::previousVersion(app::exeFolder()), std::string("1.0.0"));
    put(L"ddraw.dll", "uaRO Graphics ddraw, damaged");
    CHECK(app::installer::putPackage(app::exeFolder(), stage("2.0.0"), true).ok);  // a repair
    CHECK_EQ(at(L"ddraw.dll"), std::string("uaRO Graphics ddraw 2.0.0"));
    CHECK_EQ(at(L"uaro-graphics\\previous\\ddraw.dll"), std::string("uaRO Graphics ddraw 1.0.0"));
}

// What install.bat did after the files, now finishInstall's.
TEST(finish_install_puts_the_template_for_a_fresh_install) {
    client();
    put(L"uaro-graphics\\defaults\\uaro-graphics.ini", "; the template\r\n[display]\r\nmode = window\r\n");
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    CHECK_EQ(at(L"uaro-graphics\\uaro-graphics.ini"), std::string("; the template\r\n[display]\r\nmode = window\r\n"));
    CHECK(fake::windows().folders.count(fake::path(L"uaro-graphics\\logs")) == 1);
}

TEST(finish_install_upgrades_an_old_settings_file) {
    client();
    put(L"uaro-graphics\\defaults\\uaro-graphics.ini", "; the template\r\n");
    put(L"uaro-graphics.ini", "[display]\r\nmode = window\r\n");  // a 0.3 file in the root
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    CHECK_EQ(at(L"uaro-graphics.ini"), std::string("<none>"));
    const std::string ini = at(L"uaro-graphics\\uaro-graphics.ini");
    CHECK(ini.rfind("[display]\r\nmode = window\r\n", 0) == 0);
    CHECK(ini.find("\r\nsharpen = 50\r\n") != std::string::npos);
}

TEST(finish_install_moves_dgvoodoos_files_aside_and_an_old_pad_away) {
    client();
    put(L"D3DImm.dll", "dgVoodoo D3DImm");
    put(L"dgVoodoo.conf", "[General]");
    put(L"dinput.dll", std::string("MZ") + '\0' + "uaro-pad.log");
    put(L"dinput8.dll", "ROExt");
    put(L"uaro-pad.moved", "dinput8.dll\r\n");
    put(L"uaro-graphics\\pad\\dinput.dll", "pad");
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    CHECK_EQ(at(L"uaro-graphics\\dgvoodoo\\D3DImm.dll"), std::string("dgVoodoo D3DImm"));
    CHECK_EQ(at(L"D3DImm.dll"), std::string("<none>"));
    CHECK_EQ(at(L"uaro-graphics\\dgvoodoo\\dgVoodoo.conf"), std::string("[General]"));
    CHECK_EQ(at(L"dgVoodoo.conf"), std::string("[General]"));  // install.bat copied it: the player's stays
    CHECK_EQ(at(L"dinput.dll"), std::string("ROExt"));
    CHECK_EQ(at(L"uaro-pad.moved"), std::string("<none>"));
    CHECK(fake::windows().folders.count(fake::path(L"uaro-graphics\\pad")) == 0);
}

TEST(finish_install_removes_our_old_scripts_only) {
    client();
    put(L"install.bat", "@echo off\r\nrem uaRO Graphics: puts our ddraw.dll into this uaRO client folder.\r\n");
    put(L"update.bat", "@echo off\r\nrem uaRO Graphics: downloads the newest build\r\n");
    put(L"get-dlss.bat", "@echo off\r\nrem uaRO Graphics: NVIDIA DLSS\r\n");
    put(L"uninstall.bat", "@echo off\r\nrem another program's\r\n");
    put(L"run.bat", "start uaRO.exe\r\n");
    put(L"uaro-graphics-update\\files\\uaro-graphics\\ddraw.dll", "left by an old update.bat");
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    CHECK_EQ(at(L"install.bat"), std::string("<none>"));
    CHECK_EQ(at(L"update.bat"), std::string("<none>"));
    CHECK_EQ(at(L"get-dlss.bat"), std::string("<none>"));
    CHECK_EQ(at(L"uninstall.bat"), std::string("@echo off\r\nrem another program's\r\n"));
    CHECK_EQ(at(L"run.bat"), std::string("start uaRO.exe\r\n"));
    CHECK(fake::windows().folders.count(fake::path(L"uaro-graphics-update")) == 0);
}

// 3.0.29-beta.47: the chat's microphone of 3.0.26-3.0.28 goes with the update - its own files, by their names
TEST(finish_install_removes_the_voice_input) {
    client();
    const std::wstring ours = L"uaro-graphics\\";
    for (const wchar_t* f : {L"uaro-voice.exe", L"licenses\\whisper-cpp-mit.txt", L"licenses\\whisper-model-mit.txt",
                             L"licenses\\silero-vad-mit.txt", L"voice\\ggml-small-q5_1.bin",
                             L"voice\\ggml-silero-v6.2.0.bin.part"})
        put(ours + f, "x");
    put(ours + L"licenses\\exo2-ofl.txt", "OFL");
    CHECK(app::installer::finishInstall(app::exeFolder(), false).ok);
    for (const auto& f : fake::windows().files)
        CHECK(f.first.find(L"voice") == std::wstring::npos && f.first.find(L"whisper") == std::wstring::npos &&
              f.first.find(L"silero") == std::wstring::npos);
    CHECK(fake::windows().folders.count(fake::path(ours + L"voice")) == 0);
    CHECK_EQ(at(ours + L"licenses\\exo2-ofl.txt"), std::string("OFL"));
    put(ours + L"voice\\mine.wav", "a player's");  // not ours: it stays, and its folder
    put(ours + L"voice\\ggml-silero-v6.2.0.bin", "x");
    app::installer::removeOldVoice(app::exeFolder());
    CHECK_EQ(at(ours + L"voice\\mine.wav"), std::string("a player's"));
    CHECK_EQ(at(ours + L"voice\\ggml-silero-v6.2.0.bin"), std::string("<none>"));
}

TEST(finish_install_leaves_the_scripts_while_one_runs) {
    client();
    put(L"update.bat", "@echo off\r\nrem uaRO Graphics: downloads the newest build\r\n");  // it runs this
    put(L"uaro-graphics-update\\files\\install.bat", "rem uaRO Graphics");
    CHECK(app::installer::finishInstall(app::exeFolder(), false).ok);
    CHECK(at(L"update.bat") != "<none>");
    CHECK(fake::windows().folders.count(fake::path(L"uaro-graphics-update")) == 1);
}

// 3.0.0-beta.2: a beta build put in puts the install on «Бета» (a tester joins so, by its setup too); a release build
// never changes the channel - a tester updated to a release stays on «Бета».
TEST(installing_a_beta_build_joins_the_beta_channel) {
    client();
    put(L"uaro-graphics\\uaro-graphics.ini", "[display]\r\nmode = window\r\n[update]\r\nchannel = release\r\n");
    put(L"uaro-graphics\\version.txt", "3.0.0-beta.2 build 2026-10-23 03:00\r\n");
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    CHECK(at(L"uaro-graphics\\uaro-graphics.ini").find("channel = beta") != std::string::npos);
    CHECK(at(L"uaro-graphics\\uaro-graphics.ini").find("channel = release") == std::string::npos);
    put(L"uaro-graphics\\version.txt", "3.0.0 build 2026-10-24 03:00\r\n");
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    CHECK(at(L"uaro-graphics\\uaro-graphics.ini").find("channel = beta") != std::string::npos);
    CHECK(at(L"uaro-graphics\\uaro-graphics.ini").rfind("[display]\r\nmode = window\r\n", 0) == 0);
}

// 3.0.25-beta.3 (the owner 9.12 «бери все», after players on Reddit called a remake's colours «eye-searing»): the
// colour starts as the game. A settings file still holding the pair the template shipped - saturation 115 and
// contrast 108, both - gets 100 and 100; [update] done = grade_as_game records the step, made once a file. Any other
// file stays as it is, byte for byte.
TEST(finish_install_brings_the_shipped_colours_to_the_games_once) {
    client();
    const std::wstring ini = L"uaro-graphics\\uaro-graphics.ini";
    put(ini, "[effects]\r\ngrade = 1\r\ngrade_saturation = 115\r\ngrade_contrast = 108\r\ngrade_vignette = 25\r\n");
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    std::map<std::string, std::string> keys = settings::readIni(at(ini));
    CHECK_EQ(keys["effects.grade_saturation"], std::string("100"));
    CHECK_EQ(keys["effects.grade_contrast"], std::string("100"));
    CHECK_EQ(keys["effects.grade_vignette"], std::string("25"));
    CHECK_EQ(keys["effects.grade"], std::string("1"));
    CHECK_EQ(keys["update.done"], std::string("grade_as_game"));
    // the player sets the old pair again: theirs from now on
    put(ini, at(ini) + "[effects]\r\ngrade_saturation = 115\r\ngrade_contrast = 108\r\n");
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    keys = settings::readIni(at(ini));
    CHECK_EQ(keys["effects.grade_saturation"], std::string("115"));
    CHECK_EQ(keys["effects.grade_contrast"], std::string("108"));
}

TEST(finish_install_keeps_the_colours_a_player_chose) {
    client();
    const std::wstring ini = L"uaro-graphics\\uaro-graphics.ini";
    put(ini, "[effects]\r\ngrade_saturation = 115\r\ngrade_contrast = 120\r\n");
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    CHECK_EQ(at(ini), std::string("[effects]\r\ngrade_saturation = 115\r\ngrade_contrast = 120\r\n"));
    put(ini, "[effects]\r\ngrade_saturation = 115\r\ngrade_contrast = 108\r\n[update]\r\ndone = grade_as_game\r\n");
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    std::map<std::string, std::string> keys = settings::readIni(at(ini));
    CHECK_EQ(keys["effects.grade_saturation"], std::string("115"));
    CHECK_EQ(keys["effects.grade_contrast"], std::string("108"));
}

TEST(finish_install_writes_the_apps_entry) {
    client();
    put(L"uaro-graphics\\version.txt", "2.10.0 build 2026-10-22 18:00\r\n");
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    CHECK(fake::windows().apps.size() == 1);
    std::map<std::wstring, std::wstring>& e = fake::windows().apps[L"uaRO Graphics"];
    CHECK(e[L"DisplayName"] == L"uaRO Graphics");
    CHECK(e[L"DisplayVersion"] == L"2.10.0");
    CHECK(e[L"UninstallString"] == L"\"" + app::exeFolder() + L"\\uaro-graphics.exe\" --uninstall");
    CHECK(e[L"InstallLocation"] == app::exeFolder());
}

// 2.10: the removal - uninstall.bat's work, and more: nothing of ours is left unless the player keeps it.
TEST(uninstall_leaves_the_folder_as_before_the_install) {
    client();
    put(L"ddraw.dll", "dgVoodoo DDraw");  // Windows finds DDraw.dll by any case; the stand-in by this one
    put(L"D3DImm.dll", "dgVoodoo D3DImm");
    put(L"dgVoodoo.conf", "[General]");
    const std::map<std::wstring, std::string> files = filesAnyCase();
    const std::set<std::wstring> folders = foldersAnyCase();
    installedAndPlayed();
    const app::installer::Result r = app::installer::uninstall(app::exeFolder(), false);
    CHECK(r.ok);
    CHECK(filesAnyCase() == files);
    CHECK(foldersAnyCase() == folders);
}

TEST(uninstall_keeps_the_settings_and_the_pack) {
    client();
    installedAndPlayed();
    put(L"uaro-graphics\\uaro-pad-binds.ini", "the characters' layouts");
    put(L"uaro-graphics\\textures\\uaro-textures.zip", "the pack");
    put(L"uaro-graphics\\backup\\2026-10-13-120000\\uaro-graphics.ini", "a copy");
    CHECK(app::installer::uninstall(app::exeFolder(), true).ok);
    CHECK_EQ(at(L"uaro-graphics\\uaro-graphics.ini"), std::string("; the template\r\n"));
    CHECK_EQ(at(L"uaro-graphics\\uaro-pad-binds.ini"), std::string("the characters' layouts"));
    CHECK_EQ(at(L"uaro-graphics\\textures\\uaro-textures.zip"), std::string("the pack"));
    CHECK_EQ(at(L"uaro-graphics\\backup\\2026-10-13-120000\\uaro-graphics.ini"), std::string("a copy"));
    CHECK_EQ(at(L"uaro-graphics\\logs\\uaro-graphics.log"), std::string("<none>"));
    CHECK_EQ(at(L"uaro-graphics\\ddraw.dll"), std::string("<none>"));
    CHECK_EQ(at(L"ddraw.dll"), std::string("<none>"));
    CHECK_EQ(at(L"uaro-graphics.exe"), std::string("<none>"));
}

TEST(uninstall_removes_the_apps_entry) {
    client();
    installedAndPlayed();
    CHECK(!fake::windows().apps.empty());
    CHECK(app::installer::uninstall(app::exeFolder(), false).ok);
    CHECK(fake::windows().apps.empty());
}

namespace {

const std::wstring kDesktop = L"C:\\Users\\player\\Desktop";  // the stand-ins' desktop (app/shortcuts)

void onDesktop(const std::wstring& name, const std::wstring& target) {
    fake::Windows& w = fake::windows();
    for (const wchar_t* f : {L"C:\\Users", L"C:\\Users\\player", L"C:\\Users\\player\\Desktop"}) w.folders.insert(f);
    w.files[kDesktop + L"\\" + name] = "lnk:" + utf8(target);
}

std::string desktop(const std::wstring& name) {
    const auto it = fake::windows().files.find(kDesktop + L"\\" + name);
    return it == fake::windows().files.end() ? "<none>" : it->second;
}

}  // namespace

// 2.11: the desktop shortcut «uaRO» opens the launcher «Гра» (decision 16): the game's own shortcuts go aside into
// uaro-graphics\shortcuts and come back on removal.
TEST(shortcuts_of_the_game_go_aside_and_come_back) {
    client();
    onDesktop(L"uaRO Online.lnk", fake::path(L"uaRO.exe"));
    onDesktop(L"Ragnarok.lnk", L"c:\\uaro\\UARO.EXE");  // the same game, another case
    onDesktop(L"Discord.lnk", L"C:\\Discord\\Discord.exe");
    CHECK(app::installer::putPackage(app::exeFolder(), stage("1.0.0"), false).ok);
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    CHECK_EQ(desktop(L"uaRO.lnk"), "lnk:" + utf8(fake::path(L"uaro-graphics.exe")));
    CHECK_EQ(desktop(L"uaRO Online.lnk"), std::string("<none>"));
    CHECK_EQ(desktop(L"Ragnarok.lnk"), std::string("<none>"));
    CHECK_EQ(at(L"uaro-graphics\\shortcuts\\uaRO Online.lnk"), "lnk:" + utf8(fake::path(L"uaRO.exe")));
    CHECK_EQ(desktop(L"Discord.lnk"), std::string("lnk:C:\\Discord\\Discord.exe"));
    CHECK(app::installer::uninstall(app::exeFolder(), false).ok);
    CHECK_EQ(desktop(L"uaRO.lnk"), std::string("<none>"));
    CHECK_EQ(desktop(L"uaRO Online.lnk"), "lnk:" + utf8(fake::path(L"uaRO.exe")));
    CHECK_EQ(desktop(L"Ragnarok.lnk"), std::string("lnk:c:\\uaro\\UARO.EXE"));
    CHECK_EQ(desktop(L"Discord.lnk"), std::string("lnk:C:\\Discord\\Discord.exe"));
}

TEST(the_shortcut_is_made_once) {
    client();
    onDesktop(L"Discord.lnk", L"C:\\Discord\\Discord.exe");
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    CHECK(desktop(L"uaRO.lnk") != "<none>");
    fake::windows().files.erase(kDesktop + L"\\uaRO.lnk");  // the player deleted it
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);  // the next update
    CHECK_EQ(desktop(L"uaRO.lnk"), std::string("<none>"));
}

namespace {

// A file anywhere, its folders made
void putAt(const std::wstring& full, const std::string& bytes) {
    fake::Windows& w = fake::windows();
    for (size_t at = full.find(L'\\'); at != std::wstring::npos; at = full.find(L'\\', at + 1))
        w.folders.insert(full.substr(0, at));
    w.files[full] = bytes;
}

const std::wstring kHd = L"C:\\Games\\uaRO-HD";

// «uaRO HD», the full client, next to the old one: its build's uaro-client.json names it
void hdClient() {
    putAt(kHd + L"\\uaRO.exe", "MZ uaRO HD");
    putAt(kHd + L"\\uaro-graphics.exe", "uaRO Graphics exe 3.0.1");
    putAt(kHd + L"\\uaro-graphics\\version.txt", "3.0.1 build 2026-10-23 18:00\r\n");
    putAt(kHd + L"\\uaro-client.json", "{\"format\":1,\"client\":\"uaRO HD\",\"version\":\"2026.10.6\",\"files\":[]}");
}

}  // namespace

// 3.0.1: the old uaRO and «uaRO HD» side by side - each its shortcut and its Apps entry, neither takes the other's
TEST(two_clients_keep_their_own_names) {
    client();
    put(L"uaro-graphics.exe", "uaRO Graphics exe 3.0.1");
    put(L"uaro-graphics\\version.txt", "3.0.1 build 2026-10-23 18:00\r\n");
    hdClient();
    onDesktop(L"Discord.lnk", L"C:\\Discord\\Discord.exe");
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    CHECK(app::installer::finishInstall(kHd, true).ok);
    CHECK_EQ(desktop(L"uaRO.lnk"), "lnk:" + utf8(fake::path(L"uaro-graphics.exe")));
    CHECK_EQ(desktop(L"uaRO HD.lnk"), "lnk:" + utf8(kHd + L"\\uaro-graphics.exe"));
    auto& apps = fake::windows().apps;
    CHECK(apps.size() == 2);
    CHECK(apps[L"uaRO Graphics"][L"InstallLocation"] == app::exeFolder());
    CHECK(apps[L"uaRO Graphics (uaRO HD)"][L"InstallLocation"] == kHd);
    CHECK(apps[L"uaRO Graphics (uaRO HD)"][L"DisplayName"] == L"uaRO Graphics (uaRO HD)");
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);  // the old client's next update
    CHECK(apps[L"uaRO Graphics (uaRO HD)"][L"InstallLocation"] == kHd);
    CHECK(app::installer::uninstall(kHd, false).ok);
    CHECK(apps.count(L"uaRO Graphics (uaRO HD)") == 0);
    CHECK(apps[L"uaRO Graphics"][L"InstallLocation"] == app::exeFolder());
    CHECK_EQ(desktop(L"uaRO HD.lnk"), std::string("<none>"));
    CHECK_EQ(desktop(L"uaRO.lnk"), "lnk:" + utf8(fake::path(L"uaro-graphics.exe")));
}

// 3.0.1: a second copy of the same client: «uaRO (2)», and the Apps entry stays the first one's while it is there
TEST(a_second_copy_does_not_take_the_first_ones_names) {
    client();
    put(L"uaro-graphics.exe", "uaRO Graphics exe 3.0.1");
    onDesktop(L"Discord.lnk", L"C:\\Discord\\Discord.exe");
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    const std::wstring copy = L"C:\\Games\\uaRO-copy";  // no uaro-client.json: the old client again
    putAt(copy + L"\\uaRO.exe", "MZ uaRO");
    putAt(copy + L"\\uaro-graphics.exe", "uaRO Graphics exe 3.0.1");
    CHECK(app::installer::finishInstall(copy, true).ok);
    CHECK_EQ(desktop(L"uaRO.lnk"), "lnk:" + utf8(fake::path(L"uaro-graphics.exe")));
    CHECK_EQ(desktop(L"uaRO (2).lnk"), "lnk:" + utf8(copy + L"\\uaro-graphics.exe"));
    auto& apps = fake::windows().apps;
    CHECK(apps.size() == 1 && apps[L"uaRO Graphics"][L"InstallLocation"] == app::exeFolder());
    fake::windows().files.erase(fake::path(L"uaro-graphics.exe"));  // the first copy deleted by hand
    app::installer::atStart(copy);
    CHECK(apps.size() == 1 && apps[L"uaRO Graphics"][L"InstallLocation"] == copy);  // its stale entry taken over
}

// 3.0.1: 3.0.0 named every client's entry «uaRO Graphics» - the HD copy's start renames its own
TEST(the_start_renames_an_entry_of_the_old_name) {
    fake::reset();
    hdClient();
    putAt(kHd + L"\\uaro-graphics\\shortcuts\\made.txt", "uaRO.lnk\r\n");  // 3.0.0 made its shortcut once
    app::writeAppsEntry(L"uaRO Graphics", kHd, "3.0.0");
    app::installer::atStart(kHd);
    auto& apps = fake::windows().apps;
    CHECK(apps.count(L"uaRO Graphics") == 0);
    CHECK(apps[L"uaRO Graphics (uaRO HD)"][L"InstallLocation"] == kHd);
    CHECK(apps[L"uaRO Graphics (uaRO HD)"][L"DisplayVersion"] == L"3.0.1");
    CHECK_EQ(desktop(L"uaRO HD.lnk"), std::string("<none>"));  // made once already
}

// 3.0.1: the full client is unpacked, not installed - its first start makes the shortcut, once
TEST(an_unpacked_client_gets_its_shortcut_at_the_start) {
    fake::reset();
    hdClient();
    onDesktop(L"Discord.lnk", L"C:\\Discord\\Discord.exe");
    app::installer::atStart(kHd);
    CHECK_EQ(desktop(L"uaRO HD.lnk"), "lnk:" + utf8(kHd + L"\\uaro-graphics.exe"));
    CHECK(fake::windows().apps.count(L"uaRO Graphics (uaRO HD)") == 1);
    fake::windows().files.erase(kDesktop + L"\\uaRO HD.lnk");  // the player deleted it: not made again
    app::installer::atStart(kHd);
    CHECK_EQ(desktop(L"uaRO HD.lnk"), std::string("<none>"));
    const std::wstring stray = L"C:\\Games\\not-a-game";  // no game in the folder: nothing made
    putAt(stray + L"\\uaro-graphics.exe", "uaRO Graphics exe 3.0.1");
    app::installer::atStart(stray);
    CHECK(fake::windows().apps.size() == 1);
}

namespace {

const std::string kGameCps = "MZ the game's cps.dll, zlib 1.1";
const std::string kGameBink = "MZ RAD Game Tools binkw32.dll";
std::string ourLib(const std::string& name, const std::string& build) {
    return "MZ uaRO Graphics client library: " + name + " " + build;
}

// A client with the game's cps.dll and binkw32.dll, a package of ours staged and put in
fake::Windows& clientWithLibraries(const std::string& build) {
    fake::Windows& w = client();
    put(L"cps.dll", kGameCps);
    put(L"binkw32.dll", kGameBink);
    put(kStaged + L"\\uaro-graphics\\clientlibs\\cps.dll", ourLib("cps.dll", build));
    put(kStaged + L"\\uaro-graphics\\clientlibs\\binkw32.dll", ourLib("binkw32.dll", build));
    return w;
}

}  // namespace

// 3.0.1-beta.5: our own libraries go into the game's root, the game's own aside (uaro-graphics\original)
TEST(the_update_puts_our_libraries_and_keeps_the_games) {
    clientWithLibraries("1");
    CHECK(app::installer::putPackage(app::exeFolder(), stage("3.0.1"), false).ok);
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    CHECK_EQ(at(L"cps.dll"), ourLib("cps.dll", "1"));
    CHECK_EQ(at(L"binkw32.dll"), ourLib("binkw32.dll", "1"));
    CHECK_EQ(at(L"uaro-graphics\\original\\cps.dll"), kGameCps);
    CHECK_EQ(at(L"uaro-graphics\\original\\binkw32.dll"), kGameBink);
    // the next package's: ours replaced, the game's kept as it was
    put(kStaged + L"\\uaro-graphics\\clientlibs\\cps.dll", ourLib("cps.dll", "2"));
    put(kStaged + L"\\uaro-graphics\\clientlibs\\binkw32.dll", ourLib("binkw32.dll", "2"));
    CHECK(app::installer::putPackage(app::exeFolder(), stage("3.0.2"), false).ok);
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    CHECK_EQ(at(L"cps.dll"), ourLib("cps.dll", "2"));
    CHECK_EQ(at(L"uaro-graphics\\original\\cps.dll"), kGameCps);
}

// 3.0.1-beta.5: each its own switch - off puts the game's back, on ours again
TEST(a_library_switched_off_is_the_games) {
    clientWithLibraries("1");
    CHECK(app::installer::putPackage(app::exeFolder(), stage("3.0.1"), false).ok);
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    put(L"uaro-graphics\\uaro-graphics.ini", "[client]\r\ncps = 0\r\n");
    app::installer::Result r;
    app::installer::syncClientLibs(app::exeFolder(), false, r);
    CHECK_EQ(at(L"cps.dll"), kGameCps);
    CHECK_EQ(at(L"uaro-graphics\\original\\cps.dll"), std::string("<none>"));
    CHECK_EQ(at(L"binkw32.dll"), ourLib("binkw32.dll", "1"));  // the other one stays ours
    put(L"uaro-graphics\\uaro-graphics.ini", "[client]\r\ncps = 1\r\n");
    app::installer::syncClientLibs(app::exeFolder(), false, r);
    CHECK_EQ(at(L"cps.dll"), ourLib("cps.dll", "1"));
    CHECK_EQ(at(L"uaro-graphics\\original\\cps.dll"), kGameCps);
}

// 3.0.1-beta.7: our mss32.dll plays through XAudio2 2.9 (Windows 10 and later): without it the game's own stays, and
// ours put in before goes back (the folder taken to an older Windows)
TEST(the_sound_library_needs_xaudio2) {
    const std::string kGameMss = "MZ RAD Game Tools mss32.dll 6.1";
    fake::Windows& w = clientWithLibraries("1");
    put(L"mss32.dll", kGameMss);
    put(kStaged + L"\\uaro-graphics\\clientlibs\\mss32.dll", ourLib("mss32.dll", "1"));
    w.xaudio2 = false;
    CHECK(app::installer::putPackage(app::exeFolder(), stage("3.0.1"), false).ok);
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    CHECK_EQ(at(L"mss32.dll"), kGameMss);
    CHECK_EQ(at(L"uaro-graphics\\original\\mss32.dll"), std::string("<none>"));
    CHECK_EQ(at(L"cps.dll"), ourLib("cps.dll", "1"));  // the others as ever
    w.xaudio2 = true;
    app::installer::Result r;
    app::installer::syncClientLibs(app::exeFolder(), false, r);
    CHECK_EQ(at(L"mss32.dll"), ourLib("mss32.dll", "1"));
    CHECK_EQ(at(L"uaro-graphics\\original\\mss32.dll"), kGameMss);
    w.xaudio2 = false;
    app::installer::syncClientLibs(app::exeFolder(), false, r);
    CHECK_EQ(at(L"mss32.dll"), kGameMss);
    CHECK_EQ(at(L"uaro-graphics\\original\\mss32.dll"), std::string("<none>"));
}

// 3.0.1-beta.8: ROExt's dinput8.dll goes aside - the driver does its work - and its dinput8.ini's settings come into
// uaro-graphics.ini [roext]; off: ROExt back; a dinput8.dll not ROExt's (ReShade's) stays where it is
TEST(roext_goes_aside_with_its_settings) {
    const std::string kRoext = std::string("MZ") + '\0' + "ROExt" + '\0' + ".\\dinput8.ini" + '\0';
    const std::string kRoextIni = "[ROExt]\r\nAutoFreeCPU = 4\r\nRemapMouseButtons = 1\r\nWindowLock = 1\r\n"
                                  "WindowWidth = 1600\r\nWindowHeight = 863\r\nCodePage = -1\r\n";
    clientWithLibraries("1");
    put(L"dinput8.dll", kRoext);
    put(L"dinput8.ini", kRoextIni);
    CHECK(app::installer::putPackage(app::exeFolder(), stage("3.0.1"), false).ok);
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    CHECK_EQ(at(L"dinput8.dll"), std::string("<none>"));
    CHECK_EQ(at(L"uaro-graphics\\original\\dinput8.dll"), kRoext);
    CHECK_EQ(at(L"dinput8.ini"), kRoextIni);  // the player's, for ROExt's return
    auto ini = settings::readIni(at(L"uaro-graphics\\uaro-graphics.ini"));
    CHECK_EQ(ini["roext.mouse_buttons"], std::string("1"));
    CHECK_EQ(ini["roext.free_cpu"], std::string("4"));
    CHECK_EQ(ini["display.window_lock"], std::string("1"));
    CHECK_EQ(ini["display.game_width"], std::string("1600"));
    CHECK_EQ(ini["display.game_height"], std::string("863"));
    CHECK_EQ(ini["roext.code_page"], std::string("-1"));
    app::installer::Result r;
    put(L"uaro-graphics\\uaro-graphics.ini", "[client]\r\nroext = 0\r\n");  // off: ROExt back
    app::installer::syncClientLibs(app::exeFolder(), false, r);
    CHECK_EQ(at(L"dinput8.dll"), kRoext);
    CHECK_EQ(at(L"uaro-graphics\\original\\dinput8.dll"), std::string("<none>"));
    CHECK(settings::readIni(at(L"uaro-graphics\\uaro-graphics.ini")).count("roext.free_cpu") == 0);
    put(L"uaro-graphics\\uaro-graphics.ini", "[client]\r\nroext = 1\r\n");
    put(L"dinput8.dll", "MZ ReShade's dinput8.dll");  // not ROExt's: left alone, nothing brought over
    app::installer::syncClientLibs(app::exeFolder(), false, r);
    CHECK_EQ(at(L"dinput8.dll"), std::string("MZ ReShade's dinput8.dll"));
    CHECK(settings::readIni(at(L"uaro-graphics\\uaro-graphics.ini")).count("roext.free_cpu") == 0);
}

// 3.0.1-beta.5: the removal puts the game's own libraries back
TEST(uninstall_puts_the_games_libraries_back) {
    clientWithLibraries("1");
    CHECK(app::installer::putPackage(app::exeFolder(), stage("3.0.1"), false).ok);
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    CHECK(app::installer::uninstall(app::exeFolder(), false).ok);
    CHECK_EQ(at(L"cps.dll"), kGameCps);
    CHECK_EQ(at(L"binkw32.dll"), kGameBink);
}

// 3.0.1-beta.5: the game open - nothing moves (the next start of the app or Apply does it); never a root without one
TEST(a_running_game_keeps_its_libraries) {
    fake::Windows& w = clientWithLibraries("1");
    CHECK(app::installer::putPackage(app::exeFolder(), stage("3.0.1"), false).ok);
    w.gameRunning = true;
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    CHECK_EQ(at(L"cps.dll"), kGameCps);
    w.gameRunning = false;
    app::installer::Result r;
    app::installer::syncClientLibs(app::exeFolder(), false, r);
    CHECK_EQ(at(L"cps.dll"), ourLib("cps.dll", "1"));
    fake::windows().files.erase(fake::path(L"uaro-graphics\\original\\cps.dll"));  // no original kept: ours stays
    put(L"uaro-graphics\\uaro-graphics.ini", "[client]\r\ncps = 0\r\n");
    app::installer::syncClientLibs(app::exeFolder(), false, r);
    CHECK_EQ(at(L"cps.dll"), ourLib("cps.dll", "1"));
}

// 3.0.28-beta.36: a «repair» that brought a newer version left the rollback point of an older one - a rollback then put
// a part of it among the newer files
TEST(a_repair_with_a_newer_version_is_an_update) {
    client();
    const auto staged = [](const std::string& v, const std::string& a, const std::string& b) {
        stage(v);
        put(kStaged + L"\\uaro-graphics\\a.bin", a);
        put(kStaged + L"\\uaro-graphics\\b.bin", b);
        return fake::path(kStaged);
    };
    const std::wstring d = app::exeFolder();
    CHECK(app::installer::putPackage(d, staged("1.0.0", "a1", "b1"), false).ok);
    CHECK(app::installer::putPackage(d, staged("2.0.0", "a2", "b1"), false).ok);
    CHECK(app::installer::putPackage(d, staged("3.0.0", "a2", "b3"), true).ok);
    CHECK_EQ(app::installer::previousVersion(d), std::string("2.0.0"));
    CHECK(app::installer::rollBack(d).ok);
    CHECK_EQ(at(L"uaro-graphics\\a.bin"), std::string("a2"));
    CHECK_EQ(at(L"uaro-graphics\\b.bin"), std::string("b1"));
}

// a file held in the old rollback point: no half a version to go back to
TEST(a_held_rollback_point_is_never_half) {
    fake::Windows& w = client();
    const std::wstring d = app::exeFolder();
    CHECK(app::installer::putPackage(d, stage("1.0.0"), false).ok);
    CHECK(app::installer::putPackage(d, stage("2.0.0"), false).ok);
    w.locked.insert(fake::path(L"uaro-graphics\\update\\older\\uaro-graphics.exe"));  // held as it moves
    CHECK(app::installer::putPackage(d, stage("3.0.0"), false).ok);
    CHECK_EQ(app::installer::previousVersion(d), std::string("2.0.0"));
    CHECK_EQ(at(L"uaro-graphics\\previous\\uaro-graphics.exe"), std::string("uaRO Graphics exe 2.0.0"));
}

TEST(uninstall_keeps_all_the_player_made) {
    client();
    installedAndPlayed();
    const wchar_t* const mine[] = {L"hud-layout.txt", L"layouts\\c1.txt", L"hotbar-bars.txt", L"mvp.txt", L"kills.txt",
                                   L"profiles\\p.ini", L"ui\\themes\\t.txt", L"reports\\computer.txt",
                                   L"chat-logs\\2026-12-29.txt"};
    for (const wchar_t* f : mine) put(std::wstring(L"uaro-graphics\\") + f, "mine");
    const app::installer::Result r = app::installer::uninstall(app::exeFolder(), true);
    CHECK(r.ok && r.left.empty());
    for (const wchar_t* f : mine) CHECK_EQ(at(std::wstring(L"uaro-graphics\\") + f), std::string("mine"));
    CHECK_EQ(at(L"uaro-graphics\\uaro-render64.exe"), std::string("<none>"));
    CHECK_EQ(at(L"uaro-graphics\\cache\\pipelines.txt"), std::string("<none>"));
}

TEST(uninstall_says_what_stayed_and_keeps_the_games_library) {
    fake::Windows& w = client();
    installedAndPlayed();
    put(L"uaro-graphics\\original\\cps.dll", "the game's own");
    put(L"cps.dll", "uaRO Graphics client library");
    w.locked.insert(fake::path(L"uaro-graphics\\uaro-render64.exe"));
    w.locked.insert(fake::path(L"uaro-graphics\\original\\cps.dll"));
    const app::installer::Result r = app::installer::uninstall(app::exeFolder(), false);
    CHECK(r.ok);
    CHECK_EQ(int(r.left.size()), 2);
    CHECK_EQ(at(L"uaro-graphics\\original\\cps.dll"), std::string("the game's own"));
    CHECK_EQ(at(L"uaro-graphics\\version.txt"), std::string("<none>"));
}

// 3.0.29-beta.33: [roext]'s window keys move into [display] as an update ends, and back under an older version
TEST(installer_moves_the_windows_keys) {
    clientWithLibraries("1");
    put(L"uaro-graphics\\uaro-graphics.ini", 
        "[roext]\r\nwindow_lock = 0\r\nwindow_width = 1097\r\nwindow_height = 617\r\n");
    CHECK(app::installer::putPackage(app::exeFolder(), stage("3.0.30"), false).ok);
    CHECK(app::installer::finishInstall(app::exeFolder(), true).ok);
    auto ini = settings::readIni(at(L"uaro-graphics\\uaro-graphics.ini"));
    CHECK(ini["display.game_width"] == "1097" && ini["display.window_lock"] == "0" && !ini.count("roext.window_width"));
    CHECK(app::installer::putPackage(app::exeFolder(), stage("3.0.28"), false).ok);
    ini = settings::readIni(at(L"uaro-graphics\\uaro-graphics.ini"));
    CHECK(ini["roext.window_width"] == "1097" && ini["roext.window_lock"] == "0" && !ini.count("display.game_width"));
}
