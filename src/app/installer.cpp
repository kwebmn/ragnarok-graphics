#include "app/installer.hpp"

#include <map>
#include <set>
#include <utility>
#include <vector>

#include "app/app_disk.hpp"
#include "app/client_patch.hpp"
#include "app/files.hpp"
#include "app/registry.hpp"
#include "app/shortcuts.hpp"
#include "app/system.hpp"
#include "core/exe_laa.hpp"
#include "core/client_libs.hpp"
#include "app/text.hpp"
#include "core/ini_upgrade.hpp"
#include "core/layout.hpp"
#include "core/layout_migration.hpp"
#include "core/roext.hpp"
#include "core/settings/ini_edit.hpp"
#include "core/settings/input_module.hpp"
#include "core/settings/pad_files.hpp"
#include "core/update_check.hpp"
#include "core/version.hpp"

namespace uagfx::app::installer {
namespace {

std::wstring join(const std::wstring& a, const std::wstring& b) { return a + L"\\" + b; }

std::wstring parentOf(const std::wstring& path) {
    const size_t slash = path.find_last_of(L'\\');
    return slash == std::wstring::npos ? L"" : path.substr(0, slash);
}

// A folder and the ones above it that are missing.
bool makeFolders(const std::wstring& path) {
    if (path.empty() || dirExists(path)) return true;
    const std::wstring up = parentOf(path);
    return (up.empty() || makeFolders(up)) && makeFolder(path);
}

// Every file under `folder`, relative to it ("a\\b.txt"), folders' files after the folder's own.
void filesUnder(const std::wstring& folder, const std::wstring& prefix, std::vector<std::wstring>& out) {
    for (const std::wstring& f : listFolder(folder, false)) out.push_back(prefix + f);
    for (const std::wstring& d : listFolder(folder, true)) filesUnder(join(folder, d), prefix + d + L"\\", out);
}

std::vector<std::wstring> filesUnder(const std::wstring& folder) {
    std::vector<std::wstring> out;
    if (dirExists(folder)) filesUnder(folder, L"", out);
    return out;
}

bool ours(const std::string& bytes) { return bytes.find("uaRO Graphics") != std::string::npos; }

bool samePath(std::wstring a, std::wstring b) {
    for (std::wstring* s : {&a, &b})
        for (wchar_t& c : *s) c = c >= L'A' && c <= L'Z' ? wchar_t(c - L'A' + L'a') : c == L'/' ? L'\\' : c;
    return a == b;
}

std::wstring nameOf(const std::wstring& path) { return path.substr(path.find_last_of(L'\\') + 1); }

std::wstring lowerCase(std::wstring s) {
    for (wchar_t& c : s) c = c >= L'A' && c <= L'Z' ? wchar_t(c - L'A' + L'a') : c;
    return s;
}

// 3.0.1: "<name>.lnk" on the desktop - or "<name> (2).lnk" up to (9) while a file there is no shortcut to `app`
// (another copy's whose program is still there, or the player's own); "" when all are taken
std::wstring freeShortcut(const std::wstring& desk, const std::wstring& name, const std::wstring& app) {
    const std::vector<Shortcut> links = desktopShortcuts();
    for (int n = 1; n <= 9; ++n) {
        const std::wstring file = name + (n == 1 ? L"" : L" (" + std::to_wstring(n) + L")") + L".lnk";
        bool free = !fileExists(join(desk, file));
        for (const Shortcut& s : links)
            free = free || (samePath(s.path, join(desk, file)) && (samePath(s.target, app) || !fileExists(s.target)));
        if (free) return file;
    }
    return L"";
}

// 2.11: once - the desktop's shortcuts of the game go aside into uaro-graphics\shortcuts and «uaRO» (the launcher,
// the game's icon) takes their place; a player who deleted «uaRO» does not get it back from an update. 3.0.1: named
// after the client («uaRO HD»), never over another copy's.
void placeShortcut(const std::wstring& dir, Result& r) {
    const std::wstring aside = join(dir, wide(layout::kShortcuts)), marker = join(aside, L"made.txt");
    const std::wstring desk = desktopFolder();
    if (fileExists(marker) || desk.empty() || !makeFolders(aside)) return;
    for (const Shortcut& s : desktopShortcuts())
        if (samePath(s.target, join(dir, L"uaRO.exe")) && moveFile(s.path, join(aside, nameOf(s.path)), true))
            r.log.push_back("installer: the game's shortcut " + utf8(nameOf(s.path)) + " aside");
    const std::wstring app = join(dir, L"uaro-graphics.exe");
    const std::wstring name = freeShortcut(desk, namesOf(dir).shortcut, app);
    if (!name.empty() && makeShortcut(join(desk, name), app, dir, join(dir, L"uaRO.exe")))
        r.log.push_back("installer: the shortcut " + utf8(name) + " on the desktop");
    writeFileAtomic(marker, utf8(name) + "\r\n");
}

// 3.0.1: this folder's entry in Windows' Apps under its client's name - an entry of this folder under another name
// goes (3.0.0 named every client «uaRO Graphics»); the name held by another copy whose program is still there is left
// to it, an entry of a folder gone is taken over
void putAppsEntry(const std::wstring& dir, const std::string& version, Result& r) {
    const std::wstring name = namesOf(dir).apps;
    bool right = false;
    for (const AppsEntry& e : appsEntries()) {
        const bool named = lowerCase(e.name) == lowerCase(name);
        if (samePath(e.dir, dir)) {
            if (!named && removeAppsEntry(e.name))
                r.log.push_back("installer: the Apps entry " + utf8(e.name) + " renamed");
            right = right || (named && e.version == version);
        } else if (named && fileExists(join(e.dir, L"uaro-graphics.exe"))) {
            r.log.push_back("installer: Apps lists another copy as " + utf8(name) + " - left to it");
            return;
        }
    }
    if (!right && !writeAppsEntry(name, dir, version)) r.log.push_back("installer: Windows refused the entry in Apps");
}

std::string versionOf(const std::wstring& dir) {  // uaro-graphics\version.txt's line, else this app's
    std::string version;
    readFile(join(dir, L"uaro-graphics\\version.txt"), version);
    while (!version.empty() && (version.back() == '\r' || version.back() == '\n')) version.pop_back();
    return version;
}

// The removal's: the game's shortcuts back where they were, «uaRO» away.
void restoreShortcuts(const std::wstring& dir) {
    const std::wstring aside = join(dir, wide(layout::kShortcuts)), desk = desktopFolder();
    if (desk.empty()) return;
    for (const Shortcut& s : desktopShortcuts())
        if (samePath(s.target, join(dir, L"uaro-graphics.exe"))) deleteFile(s.path);
    for (const std::wstring& name : listFolder(aside, false))
        if (name.size() > 4 && name.compare(name.size() - 4, 4, L".lnk") == 0 && !fileExists(join(desk, name)))
            moveFile(join(aside, name), join(desk, name), false);
}

// The moves done, undone in the reverse order when a later one fails.
struct Journal {
    std::vector<std::pair<std::wstring, std::wstring>> done;
    bool move(const std::wstring& from, const std::wstring& to) {
        if (!makeFolders(parentOf(to)) || !moveFile(from, to, false)) return false;
        done.emplace_back(from, to);
        return true;
    }
    void undo() {
        for (auto it = done.rbegin(); it != done.rend(); ++it) moveFile(it->second, it->first, true);
        done.clear();
    }
};

Result failed(Journal& j, const std::wstring& what) {
    j.undo();
    Result r;
    r.ok = false;
    r.error = what;
    return r;
}

// [update] done: the one-time steps an update made in this settings file, by name (commas between).
std::vector<std::string> stepsDone(const std::map<std::string, std::string>& keys) {
    std::vector<std::string> out;
    const auto it = keys.find("update.done");
    if (it == keys.end()) return out;
    std::string word;
    for (const char c : it->second + ",") {
        if (c != ',' && c != ' ' && c != '\t') {
            word += c;
        } else if (!word.empty()) {
            out.push_back(word);
            word.clear();
        }
    }
    return out;
}

// 3.0.25-beta.3 (the owner 9.12 «бери все», after players on Reddit called a remake's colours «eye-searing»): the
// colour starts as the game. A file still holding the pair the template shipped - saturation 115 and contrast 108,
// both - gets 100 and 100, once ([update] done = grade_as_game): the old pair set again later is the player's. Any
// other file is left as it is.
std::string gradeAsGame(const std::string& text) {
    const std::map<std::string, std::string> keys = settings::readIni(text);
    std::vector<std::string> done = stepsDone(keys);
    for (const std::string& step : done)
        if (step == "grade_as_game") return text;
    const auto saturation = keys.find("effects.grade_saturation"), contrast = keys.find("effects.grade_contrast");
    if (saturation == keys.end() || saturation->second != "115" || contrast == keys.end() ||
        contrast->second != "108")
        return text;
    done.push_back("grade_as_game");
    std::string list;
    for (const std::string& step : done) list += (list.empty() ? "" : ", ") + step;
    return settings::applyIniEdits(text, {{"effects", "grade_saturation", "100"},
                                          {"effects", "grade_contrast", "100"},
                                          {"update", "done", list}});
}

}  // namespace

namespace {

// 3.0.29-beta.33: an older version over this one reads the game's window's settings in [roext]
void windowKeysFor(const std::wstring& dir, const std::string& version) {
    if (version.empty() || !update::newer("3.0.29-beta.33", update::bare(version))) return;
    const std::wstring path = ourFile(dir, layout::File::Ini);
    std::string ini;
    if (!readFile(path, ini)) return;
    const std::string back = gamewindow::keysBack(ini);
    if (back != ini) writeFileAtomic(path, back);
}

}  // namespace

Result putPackage(const std::wstring& dir, const std::wstring& staged, bool repair) {
    const std::wstring work = join(dir, wide(layout::kUpdateWork));
    const std::wstring previousNew = join(work, L"previous"), replaced = join(work, L"replaced");
    const std::wstring root = join(work, L"root");
    Journal j;
    if (!fileExists(join(staged, L"uaro-graphics\\ddraw.dll")))
        return failed(j, L"the package has no uaro-graphics\\ddraw.dll");
    // 3.0.28-beta.36: a «repair» with another version is an update - the version before it is kept, else a rollback
    // later put files of an older one among the newer ones
    if (repair) {
        const std::string next = versionOf(staged), now = versionOf(dir);
        repair = next.empty() || now.empty() || update::bare(next) == update::bare(now);
    }
    const std::wstring older = join(work, L"older");
    for (const std::wstring& left : {previousNew, replaced, root, older}) removeTree(left);
    // The root's copies of ddraw.dll and uaro-graphics.exe, from the package's uaro-graphics\.
    std::vector<std::pair<std::wstring, std::wstring>> files;  // the staged file, where it goes (relative)
    for (const std::wstring& f : filesUnder(join(staged, L"uaro-graphics")))
        files.emplace_back(join(join(staged, L"uaro-graphics"), f), L"uaro-graphics\\" + f);
    for (const wchar_t* name : {L"ddraw.dll", L"uaro-graphics.exe"}) {
        std::string bytes;
        if (!readFile(join(join(staged, L"uaro-graphics"), name), bytes)) continue;
        if (!makeFolders(root) || !writeFileAtomic(join(root, name), bytes))
            return failed(j, L"cannot write " + join(root, name));
        files.emplace_back(join(root, name), name);
    }
    int put = 0, kept = 0;
    for (const auto& [from, relative] : files) {
        const std::wstring to = join(dir, relative);
        std::string now, next;
        if (readFile(to, now)) {
            if (readFile(from, next) && next == now) continue;
            std::wstring aside = join(repair ? replaced : previousNew, relative);
            if (relative == L"ddraw.dll" && !ours(now)) {  // dgVoodoo's, kept for the removal
                aside = join(dir, wide(layout::now(layout::File::DgVoodoo))) + L"\\DDraw.dll";
                if (fileExists(aside) && !j.move(aside, join(replaced, L"dgvoodoo-DDraw.dll")))
                    return failed(j, L"cannot replace " + aside);
            } else if (!repair) {
                ++kept;
            }
            if (!j.move(to, aside)) return failed(j, L"cannot replace " + to);
        }
        if (!j.move(from, to)) return failed(j, L"cannot put " + to);
        ++put;
    }
    Result r;
    if (!filesUnder(previousNew).empty()) {
        const std::wstring previous = join(dir, wide(layout::kPrevious));
        // 3.0.28-beta.36: moved whole before it goes - a file held in it left half a version to roll back to
        const bool free = !dirExists(previous) || moveFile(previous, older, false);
        if (!free || !moveFile(previousNew, previous, false))
            r.log.push_back("installer: the rollback point was not kept");
        removeTree(older);
    }
    removeTree(replaced);
    r.log.push_back("installer: " + std::to_string(put) + " file(s) put, " + std::to_string(kept) +
                    " kept in uaro-graphics\\previous");
    windowKeysFor(dir, versionOf(dir));
    return r;
}

Result putFiles(const std::wstring& dir, const std::wstring& staged) {
    const std::wstring replaced = join(join(dir, wide(layout::kUpdateWork)), L"replaced");
    Journal j;
    removeTree(replaced);
    int put = 0;
    for (const std::wstring& relative : filesUnder(staged)) {
        const std::wstring from = join(staged, relative), to = join(dir, relative);
        std::string now, next;
        if (readFile(to, now) && readFile(from, next) && now == next) continue;
        if (fileExists(to) && !j.move(to, join(replaced, relative))) return failed(j, L"cannot replace " + to);
        if (!j.move(from, to)) return failed(j, L"cannot put " + to);
        ++put;
    }
    removeTree(replaced);
    Result r;
    r.log.push_back("installer: " + std::to_string(put) + " file(s) put");
    return r;
}

bool canRollBack(const std::wstring& dir) { return !previousVersion(dir).empty(); }

std::string previousVersion(const std::wstring& dir) {
    std::string text;
    if (!readFile(join(dir, wide(layout::kPrevious)) + L"\\uaro-graphics\\version.txt", text)) return "";
    while (!text.empty() && (text.back() == '\r' || text.back() == '\n')) text.pop_back();
    return update::bare(text);
}

Result rollBack(const std::wstring& dir) {
    const std::wstring previous = join(dir, wide(layout::kPrevious));
    const std::wstring rolled = join(join(dir, wide(layout::kUpdateWork)), L"rolled");
    Journal j;
    const std::vector<std::wstring> files = filesUnder(previous);
    if (files.empty()) return failed(j, L"there is no previous version");
    removeTree(rolled);
    for (const std::wstring& relative : files) {
        const std::wstring to = join(dir, relative);
        if (fileExists(to) && !j.move(to, join(rolled, relative))) return failed(j, L"cannot replace " + to);
        if (!j.move(join(previous, relative), to)) return failed(j, L"cannot put back " + to);
    }
    windowKeysFor(dir, versionOf(dir));
    removeTree(previous);
    removeTree(rolled);  // the running uaro-graphics.exe among them stays until the next update's start
    Result r;
    r.log.push_back("installer: " + std::to_string(files.size()) + " file(s) of the previous version back");
    return r;
}

Result finishInstall(const std::wstring& dir, bool scripts) {
    Result r;
    // A 2.x root settings file: what older versions lack goes in before it moves (a 2.8 file is never upgraded).
    const std::wstring rootIni = join(dir, wide(layout::before(layout::File::Ini)));
    std::string text;
    if (readFile(rootIni, text)) {
        const std::string upgraded = upgradeIni(text);
        if (upgraded != text && writeFileAtomic(rootIni, upgraded))
            r.log.push_back("installer: the 2.x settings file got the keys it lacked");
    }
    AppDisk disk;
    for (const std::string& line : layout::migrate(utf8(dir), disk)) r.log.push_back(line);
    for (const char* folder : layout::kMadeAtStart) makeFolders(ourPlace(dir, folder));
    const std::wstring dg = join(dir, wide(layout::now(layout::File::DgVoodoo)));
    if (fileExists(join(dir, L"D3DImm.dll")) && makeFolders(dg) &&
        moveFile(join(dir, L"D3DImm.dll"), join(dg, L"D3DImm.dll"), true))
        r.log.push_back("installer: dgVoodoo's D3DImm.dll into uaro-graphics\\dgvoodoo");
    std::string conf;
    if (readFile(join(dir, L"dgVoodoo.conf"), conf) && makeFolders(dg))
        writeFileAtomic(join(dg, L"dgVoodoo.conf"), conf);  // install.bat copied it: the player's one stays
    const std::wstring ini = join(dir, wide(layout::now(layout::File::Ini)));
    std::string templ;
    if (!fileExists(ourFile(dir, layout::File::Ini)) && readFile(join(dir, wide(layout::kIniTemplate)), templ) &&
        writeFileAtomic(ini, templ))
        r.log.push_back("installer: the settings file from the package's template");
    std::string settingsText;
    if (readFile(ini, settingsText)) {
        const std::string stepped = gradeAsGame(settingsText);
        if (stepped != settingsText && writeFileAtomic(ini, stepped))
            r.log.push_back("installer: the colour's old shipped saturation and contrast - as the game's, 100 %");
    }
    if (readFile(ini, settingsText)) {  // 3.0.29-beta.33: the game's window, [display]'s now
        const std::string moved = gamewindow::keysMoved(settingsText);
        if (moved != settingsText && writeFileAtomic(ini, moved))
            r.log.push_back("installer: the game's window's settings from [roext] into [display]");
    }
    const std::string version = versionOf(dir);
    // 3.0.0-beta.2: a beta build puts the install on «Бета» (a tester joins so); a release build leaves the channel
    std::string current;
    if (update::preRelease(update::bare(version)) && readFile(ini, current)) {
        const std::string beta = settings::applyIniEdits(current, {{"update", "channel", "beta"}});
        if (beta != current && writeFileAtomic(ini, beta))
            r.log.push_back("installer: a beta build - the beta channel");
    }
    removeOldPad(dir);
    removeTree(join(dir, L"uaro-graphics\\pad"));
    if (scripts) removeOldScripts(dir);
    removeOldVoice(dir);
    syncClientLibs(dir, false, r);  // 3.0.1-beta.5: ours in the game's root, the game's own aside
    placeShortcut(dir, r);
    putAppsEntry(dir, version.empty() ? std::string(kVersion) : update::bare(version), r);
    return r;
}

namespace {

// 3.0.1-beta.8: dinput8.ini's settings, as ROExt read them (its own defaults without it), into uaro-graphics.ini
// [roext] - the driver does ROExt's work from there
void bringRoextSettings(const std::wstring& dir, Result& r) {
    std::string roextIni, ini;
    readFile(join(dir, L"dinput8.ini"), roextIni);
    const std::wstring path = ourFile(dir, layout::File::Ini);
    readFile(path, ini);
    std::vector<settings::IniEdit> edits;
    for (const auto& kv : roext::iniValues(roext::fromDinput8Ini(roextIni)))
        edits.push_back({"roext", kv.first, kv.second});
    for (const auto& kv : gamewindow::iniValues(roext::windowFromDinput8Ini(roextIni)))
        edits.push_back({"display", kv.first, kv.second});
    r.log.push_back(writeFileAtomic(path, settings::applyIniEdits(ini, edits))
                        ? "installer: ROExt's settings (dinput8.ini) in uaro-graphics.ini"
                        : "installer: cannot write ROExt's settings into uaro-graphics.ini");
}

}  // namespace

void syncClientLibs(const std::wstring& dir, bool off, Result& r) {
    syncExeMemory(dir, off, r);  // 3.0.22-beta.44
    if (running(join(dir, L"uaRO.exe"))) {  // the game holds them: the next sync
        r.log.push_back("installer: the game is running - its libraries are left as they are");
        return;
    }
    std::string ini;
    readFile(ourFile(dir, layout::File::Ini), ini);
    const std::map<std::string, std::string> keys = settings::readIni(ini);
    const std::wstring ours = join(dir, wide(layout::kClientLibs)), kept = join(dir, wide(layout::kOriginals));
    for (const client_libs::Lib& lib : client_libs::all()) {
        const std::wstring name = wide(lib.file), root = join(dir, name), aside = join(kept, name);
        const auto key = keys.find(std::string("client.") + lib.key);
        const bool can = !lib.needsXAudio2 || hasXAudio2();  // 3.0.1-beta.7: mss32.dll plays through it
        const bool wanted = !off && can && (key == keys.end() || key->second != "0");
        if (!off && !can) r.log.push_back("installer: no XAudio2 2.9 (Windows 10 and later) - the game's own " +
                                          std::string(lib.file));
        if (lib.aside) {  // 3.0.1-beta.8: ROExt's - the driver does its work; another program's dll stays
            std::string now;
            const bool there = readFile(root, now);
            if (there && settings::identifyModule(lib.file, std::vector<uint8_t>(now.begin(), now.end())).kind !=
                             settings::ModuleKind::Roext)
                continue;
            const client_libs::Step step = client_libs::decideAside(
                wanted, there ? client_libs::Root::Game : client_libs::Root::Missing, fileExists(aside));
            if (step == client_libs::Step::PutAside) {
                if (makeFolders(kept) && moveFile(root, aside, true)) {
                    r.log.push_back("installer: ROExt's " + std::string(lib.file) +
                                    " aside - the driver does its work");
                    bringRoextSettings(dir, r);
                } else {
                    r.log.push_back("installer: ROExt's " + std::string(lib.file) + " could not go aside");
                }
            } else if (step == client_libs::Step::RestoreOriginal) {
                r.log.push_back(moveFile(aside, root, true) ? "installer: ROExt's own " + std::string(lib.file)
                                                            : "installer: cannot put back " + std::string(lib.file));
            }
            continue;
        }
        std::string package, now;
        const bool haveOurs = readFile(join(ours, name), package) && client_libs::ours(package);
        client_libs::Root state = client_libs::Root::Missing;
        if (readFile(root, now))
            state = !client_libs::ours(now) ? client_libs::Root::Game
                    : now == package        ? client_libs::Root::Ours
                                            : client_libs::Root::OursOther;
        const client_libs::Step step = client_libs::decide(wanted, haveOurs, state, fileExists(aside));
        if (step == client_libs::Step::PutOurs) {
            if (state == client_libs::Root::Game && !(makeFolders(kept) && moveFile(root, aside, true))) {
                r.log.push_back("installer: the game's " + std::string(lib.file) + " could not go aside");
                continue;
            }
            r.log.push_back(writeFileAtomic(root, package) ? "installer: our " + std::string(lib.file)
                                                           : "installer: cannot put our " + std::string(lib.file));
        } else if (step == client_libs::Step::RestoreOriginal) {
            r.log.push_back(moveFile(aside, root, true) ? "installer: the game's own " + std::string(lib.file)
                                                        : "installer: cannot put back " + std::string(lib.file));
        }
    }
}

// 3.0.22-beta.44 (the owner 21.11: «да» - R-6W84UK 2767 MB of the game's address space free with it, 266 without):
// uaRO.exe large address aware - [client] exe_4gb (on unless 0); the game's own exe kept once in uaro-graphics\original
void syncExeMemory(const std::wstring& dir, bool off, Result& r) {
    const std::wstring exe = join(dir, L"uaRO.exe");
    if (running(exe)) return;  // the game holds it: the next sync
    std::string ini, bytes;
    readFile(ourFile(dir, layout::File::Ini), ini);
    const std::map<std::string, std::string> keys = settings::readIni(ini);
    const auto key = keys.find("client.exe_4gb");
    const bool wanted = !off && (key == keys.end() || key->second != "0");
    if (!readFile(exe, bytes)) return;
    const exelaa::State now = exelaa::stateOf(bytes);
    if (now == exelaa::State::NotExe || (now == exelaa::State::Set) == wanted) return;
    if (wanted) {
        const std::wstring kept = join(dir, wide(layout::kOriginals)), own = join(kept, L"uaRO.exe");
        if (!fileExists(own) && !(makeFolders(kept) && writeFileAtomic(own, bytes))) {
            r.log.push_back("installer: the game's uaRO.exe could not be kept - its 4 GB mark not set");
            return;
        }
    }
    exelaa::set(bytes, wanted);
    r.log.push_back(writeFileAtomic(exe, bytes)
                        ? (wanted ? "installer: uaRO.exe large address aware - 4 GB for the game"
                                  : "installer: uaRO.exe without the 4 GB mark, as the game's own")
                        : "installer: cannot write uaRO.exe's 4 GB mark");
}

Names namesOf(const std::wstring& dir) {
    const std::string client = client_patch::clientName(clientOf(dir).client);  // unknown: the old name
    Names n;
    n.shortcut = wide(client);
    n.apps = client_patch::sameClient(client, client_patch::kOldClient) ? L"uaRO Graphics"
                                                                         : L"uaRO Graphics (" + wide(client) + L")";
    return n;
}

void atStart(const std::wstring& dir) {
    if (!fileExists(join(dir, L"uaRO.exe"))) return;  // not a game's folder
    Result r;
    placeShortcut(dir, r);
    const std::string version = versionOf(dir);
    putAppsEntry(dir, version.empty() ? std::string(kVersion) : update::bare(version), r);
}

void removeOldPad(const std::wstring& dir) {
    std::string installed;
    if (!readFile(dir + L"\\dinput.dll", installed) ||
        settings::classifyPad(installed, "") != settings::PadFile::Pad)
        return;
    if (!deleteFile(dir + L"\\dinput.dll")) return;
    std::string moved;
    readFile(dir + L"\\uaro-pad.moved", moved);
    while (!moved.empty() && (moved.back() == '\r' || moved.back() == '\n' || moved.back() == ' ')) moved.pop_back();
    if (moved == "dinput8.dll" || moved == "dinput.dll.before-pad") {
        const std::wstring from = dir + L"\\" + wide(moved);
        std::string bytes;
        if (readFile(from, bytes) && writeFileAtomic(dir + L"\\dinput.dll", bytes)) deleteFile(from);
    }
    deleteFile(dir + L"\\uaro-pad.moved");
}

void removeOldScripts(const std::wstring& dir) {
    for (const wchar_t* name : {L"install.bat", L"update.bat", L"uninstall.bat", L"get-dlss.bat", L"get-models.bat",
                                L"use-dgvoodoo.bat", L"use-uaro.bat"}) {
        std::string bytes;
        if (readFile(join(dir, name), bytes) && ours(bytes)) deleteFile(join(dir, name));
    }
    for (const wchar_t* left :
         {L"uaro-graphics-update", L"uaro-graphics-dlss-download", L"uaro-graphics-models-download"})
        removeTree(join(dir, left));
}

void removeOldVoice(const std::wstring& dir) {
    const std::wstring folder = join(dir, wide(layout::kOurs)), models = join(folder, L"voice");
    deleteFile(join(folder, L"uaro-voice.exe"));
    for (const wchar_t* name : {L"whisper-cpp-mit.txt", L"whisper-model-mit.txt", L"silero-vad-mit.txt"})
        deleteFile(join(join(folder, L"licenses"), name));
    for (const wchar_t* name : {L"ggml-small-q5_1.bin", L"ggml-small-q5_1.bin.part", L"ggml-silero-v6.2.0.bin",
                                L"ggml-silero-v6.2.0.bin.part"})
        deleteFile(join(models, name));
    removeEmptyFolder(models);
}

Result uninstall(const std::wstring& dir, bool keep) {
    Result r;
    syncClientLibs(dir, true, r);  // 3.0.1-beta.5: the game's own libraries back before uaro-graphics\ goes
    restoreShortcuts(dir);  // 2.11: before uaro-graphics\ goes
    std::string bytes;
    if (readFile(join(dir, L"ddraw.dll"), bytes) && ours(bytes) && !deleteFile(join(dir, L"ddraw.dll"))) {
        r.ok = false;
        r.error = L"cannot remove " + join(dir, L"ddraw.dll");
        return r;
    }
    for (const char* place : {layout::now(layout::File::DgVoodoo), layout::before(layout::File::DgVoodoo)}) {
        const std::wstring dg = join(dir, wide(place));
        for (const wchar_t* name : {L"DDraw.dll", L"D3DImm.dll"})
            if (fileExists(join(dg, name)) && !fileExists(join(dir, name)) &&
                moveFile(join(dg, name), join(dir, name), false))
                r.log.push_back("installer: dgVoodoo's " + utf8(name) + " back");
        deleteFile(join(dg, L"dgVoodoo.conf"));
        removeEmptyFolder(dg);
    }
    const std::wstring self = join(dir, L"uaro-graphics.exe"), folder = join(dir, wide(layout::kOurs));
    if (fileExists(self) && !deleteFile(self)) r.left.push_back(L"uaro-graphics.exe");
    // 3.0.28-beta.36: the game's own library that could not go back stays kept - it was deleted with the folder
    bool originals = false;
    for (const client_libs::Lib& lib : client_libs::all()) {
        const std::wstring name = wide(lib.file);
        std::string now;
        if (!fileExists(join(join(dir, wide(layout::kOriginals)), name))) continue;
        originals = originals || !readFile(join(dir, name), now) || client_libs::ours(now);
    }
    const std::wstring original = nameOf(wide(layout::kOriginals));
    const auto goes = [&](const std::wstring& name, bool isFolder) {
        if (isFolder && name == original && originals) return false;
        return !keep || layout::programs(utf8(name), isFolder);
    };
    for (const std::wstring& f : listFolder(folder, false))
        if (goes(f, false) && !deleteFile(join(folder, f)))
            r.left.push_back(wide(layout::kOurs) + L"\\" + f);
    for (const std::wstring& d : listFolder(folder, true)) {
        if (goes(d, true)) removeTree(join(folder, d));
        if (goes(d, true) || d == original)
            for (const std::wstring& f : filesUnder(join(folder, d)))
                r.left.push_back(wide(layout::kOurs) + L"\\" + d + L"\\" + f);
    }
    removeEmptyFolder(folder);
    for (const std::wstring& f : r.left) r.log.push_back("installer: could not go: " + utf8(f));
    removeOldScripts(dir);
    for (const AppsEntry& e : appsEntries())  // 3.0.1: only this folder's - the other client keeps its own
        if (samePath(e.dir, dir)) removeAppsEntry(e.name);
    return r;
}

}  // namespace uagfx::app::installer
