#include "win/client_tables.hpp"

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "core/icon_reads.hpp"
#include "core/icon_queue.hpp"
#include "core/read_budget.hpp"
#include "core/buff_panel.hpp"
#include "core/hotbar_panel.hpp"
#include "core/info_card.hpp"
#include "core/pack_source.hpp"
#include "core/server_item_names.hpp"
#include "core/skill_info.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/game_files.hpp"
#include "win/game_memory.hpp"
#include "win/log.hpp"
#include "win/pack_pictures.hpp"
#include "win/paths.hpp"
#include "win/qpc.hpp"
#include "win/updates_hook.hpp"

namespace uagfx::win::clienttables {
namespace {

struct Tables {
    std::map<std::string, std::string> skills, items, files, unknown;
    bool filled = false;  // 3.0.18-beta.217: the language folder's tables read in
};

// 3.0.18-beta.188 (as Wind Walk's icon, R-.187): a table not read (the game's files busy, a map loading) read again a
// while later, a few times - not empty for the rest of the game
constexpr ULONGLONG kReadAgainMs = 3000;
constexpr int kMostReads = 6;

const Tables& tables() {
    static Tables t;
    static int reads = 0;
    static ULONGLONG lastRead = 0;
    const bool whole = !t.skills.empty() && !t.items.empty() && !t.files.empty() && !t.unknown.empty() && t.filled;
    const ULONGLONG now = GetTickCount64();
    if (reads > 0 && (whole || reads >= kMostReads || now - lastRead < kReadAgainMs)) return t;
    ++reads;
    lastRead = now;
    std::string text;
    const auto readInto = [&](std::map<std::string, std::string>& table, const char* entry) {
        if (table.empty() && readClientFile(entry, text)) table = hotbar::nameTable(text);
    };
    readInto(t.skills, "data\\skillnametable.txt");
    readInto(t.items, "data\\idnum2itemdisplaynametable.txt");
    readInto(t.files, "data\\idnum2itemresnametable.txt");
    readInto(t.unknown, "data\\num2itemdisplaynametable.txt");
    // 3.0.18-beta.217 (the owner on R-RASZHM: «а картинка у нас есть той шмотки?» - uaRO HD's own 15001-15003 have
    // pictures, named in data\english\idnum2itemresnametable.txt alone): the tables of the folder the game reads its
    // language's from (uaRO.exe 0x4EF2xx) fill what data\'s lack - an entry data\'s has is never changed
    if (!t.filled && !t.files.empty()) {
        const std::string folder = "data\\" + infocard::languageFolder(unsigned(GetUserDefaultLangID()));
        std::string body;
        if (readClientFile(folder + "idnum2itemresnametable.txt", body)) {
            t.filled = true;
            const size_t icons = hotbar::fillMissing(t.files, hotbar::nameTable(body));
            size_t names = 0, unknown = 0;
            if (readClientFile(folder + "idnum2itemdisplaynametable.txt", body))
                names = hotbar::fillMissing(t.items, hotbar::nameTable(body));
            if (readClientFile(folder + "num2itemdisplaynametable.txt", body))
                unknown = hotbar::fillMissing(t.unknown, hotbar::nameTable(body));
            LOG_INFO("client tables: %s gave %zu items' icons, %zu names, %zu unidentified names more than data\\",
                     folder.c_str(), icons, names, unknown);
        } else if (reads >= kMostReads) {
            t.filled = true;  // no such folder's table (a client without it)
        }
    }
    LOG_INFO("client tables: %zu skills' names, %zu items' names (%zu unidentified), %zu items' icons%s",
             t.skills.size(), t.items.size(), t.unknown.size(), t.files.size(), reads > 1 ? " (read again)" : "");
    return t;
}

}  // namespace

bool readClientFile(const std::string& entry, std::string& out) {
    if (readGameFile(entry, out)) return true;
    static std::unique_ptr<gamefiles::Reader> files;
    if (!files) files = std::make_unique<gamefiles::Reader>(gameDir());
    std::vector<uint8_t> bytes;
    if (!files->read(entry, bytes, nullptr)) return false;
    out.assign(bytes.begin(), bytes.end());
    // 3.0.24-beta.145: the server's items' lines as the game's own read has them (win/updates_hook: withServerItems);
    // 3.0.24-beta.147: a picture's line where this reader finds its files - updates\'s GRFs too, as the game's lookup
    const serveritems::Table t = serveritems::tableOf(entry.c_str());
    if (t != serveritems::Table::None) {
        gamefiles::Reader* const reader = files.get();
        out = serveritems::completed(t, out, nullptr, [reader](const std::string& path) {
            uint64_t size = 0;
            return reader->sizeOf(path, size);
        });
    }
    return true;
}

const std::map<std::string, std::string>& skillNames() { return tables().skills; }
const std::map<std::string, std::string>& itemNames() { return tables().items; }
const std::map<std::string, std::string>& itemFiles() { return tables().files; }
const std::map<std::string, std::string>& unknownNames() { return tables().unknown; }

bool iconPixels(const std::string& file, std::vector<uint32_t>& argb, int& width, int& height, std::string* from) {
    static const std::string kUi = "\xC0\xAF\xC0\xFA\xC0\xCE\xC5\xCD\xC6\xE4\xC0\xCC\xBD\xBA";  // 유저인터페이스
    argb.clear();
    width = height = 0;
    std::string bytes;
    if (file.empty() || !readClientFile("data\\texture\\" + kUi + "\\item\\" + file + ".bmp", bytes)) {
        if (from) *from = "not found";
        return false;
    }
    const auto* data = reinterpret_cast<const uint8_t*>(bytes.data());
    std::string name;
    if (packpictures::iconsStamp() > 0 && packpictures::ofInterface(data, bytes.size(), argb, width, height, &name)) {
        if (from) *from = "the AI texture pack (" + name + ")";
        return true;
    }
    if (!pack::decodeBmp(data, bytes.size(), argb, width, height)) {
        argb.clear();
        if (from) *from = "not a .bmp the driver reads";
        return false;
    }
    for (uint32_t& c : argb) {  // the game's magenta see-through (as its icons are keyed), the rest opaque
        const uint32_t r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
        c = r > 0xF0 && g < 0x10 && b > 0xF0 ? 0u : (c | 0xFF000000u);
    }
    if (from) *from = "the game's .bmp";
    return true;
}

namespace {
// A picture of the game's interface folder (data\texture\유저인터페이스\<folder>\<file>.bmp), its magenta clear
bool uiPixels(const char* folder, const std::string& file, std::vector<uint32_t>& argb, int& width, int& height) {
    static const std::string kUi = "\xC0\xAF\xC0\xFA\xC0\xCE\xC5\xCD\xC6\xE4\xC0\xCC\xBD\xBA";  // 유저인터페이스
    argb.clear();
    width = height = 0;
    std::string bytes;
    if (file.empty() ||
        !readClientFile("data\\texture\\" + kUi + "\\" + folder + "\\" + file + ".bmp", bytes))
        return false;
    if (!pack::decodeBmp(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), argb, width, height)) {
        argb.clear();
        return false;
    }
    for (uint32_t& c : argb) {  // the game's magenta see-through
        const uint32_t r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
        c = r > 0xF0 && g < 0x10 && b > 0xF0 ? 0u : (c | 0xFF000000u);
    }
    return true;
}
}  // namespace

const cardnames::Tables& cardWords() {
    static cardnames::Tables t;
    static int reads = 0;  // 3.0.18-beta.188: read again a while later while none came (the game's files busy)
    static ULONGLONG lastRead = 0;
    const ULONGLONG now = GetTickCount64();
    if (reads == 0 || (t.words.empty() && t.after.empty() && reads < kMostReads && now - lastRead >= kReadAgainMs)) {
        ++reads;
        lastRead = now;
        std::string prefix, postfix;
        readClientFile("data\\cardprefixnametable.txt", prefix);
        readClientFile("data\\cardpostfixnametable.txt", postfix);
        t = cardnames::read(prefix, postfix);
        LOG_INFO("cards: the cards' words in names %zu, after the name %zu", t.words.size(), t.after.size());
    }
    return t;
}

bool collectionPixels(const std::string& file, std::vector<uint32_t>& argb, int& width, int& height) {
    return uiPixels("collection", file, argb, width, height);
}

bool cardArtPixels(const std::string& file, std::vector<uint32_t>& argb, int& width, int& height) {
    return uiPixels("cardbmp", file, argb, width, height);
}

namespace {
// 3.0.20-beta.2 (R-JJE8HA: the tester's «Склад» on the release - hundreds of icons read on its first frame from a slow
// disk, each from the game's archive and the AI texture pack: the game still for 15 s): their first reads kept to
// kIconReadMs a frame (core/read_budget) - the rest in the next frames, drawn without their icon until then
constexpr double kIconReadMs = 4.0, kFrameMs = 16.0;
}  // namespace

namespace {
struct Sized {
    float radius = 0;
    panel::Picture picture;  // made again in its place: the panels keep its address a frame
};
struct Read {
    int madeFor = -2;  // 3.0.11-beta.74: packpictures::iconsStamp() it was read for (-2 never)
    std::vector<uint32_t> argb;
    int w = 0, h = 0;
    std::map<std::pair<int, int>, Sized> sized;  // by the side and the radius (tenths)
    ULONGLONG retryAt = 0;  // 3.0.18-beta.188: not found - read again then (a few times)
    int retries = 0;
};
struct Icons {
    std::map<std::string, Read> reads;
    int told = 0, toldPack = 0;
    readbudget::Budget budget{kIconReadMs, kFrameMs};  // 3.0.20-beta.2
    uint32_t waited = 0;
    bool waitTold = false;
    iconreads::Burst burst;  // 3.0.24-beta.153 (R-WVP27C): the first reads told by bursts
    iconqueue::Queue queue;  // 3.0.25-beta.28 (R-WVP27C): the ones put off, read ahead (pumpIcons)
};
Icons& iconState() {
    static Icons st;
    return st;
}

// 3.0.11-beta.74 (the owner: «иконки скилов, предметов ... грузить в текстур которые обработаны»): the AI texture
// pack's picture (4x the game's) when it has one and [interface] pack_icons is on; read again when that changes
bool dueNow(const Read& r, ULONGLONG now) {
    return packpictures::iconsStamp() != r.madeFor || (r.retryAt && now >= r.retryAt);
}

void tellBurst(Icons& st) {
    if (!st.burst.reads) return;
    const std::string line = iconreads::over(st.burst, qpc::nowMs());
    if (!line.empty()) LOG_INFO("%s", line.c_str());
}

void readIcon(Icons& st, const std::string& file, Read& r, ULONGLONG now, double readFrom) {
    const bool first = r.madeFor == -2;
    r.madeFor = packpictures::iconsStamp();
    r.retryAt = 0;
    std::string from;
    const bool found = iconPixels(file, r.argb, r.w, r.h, &from);
    if (!found && r.retries < 5) {  // 3.0.18-beta.188: again 3 s later - the game's files may have been busy
        ++r.retries;
        r.retryAt = now + 3000;
    }
    if (found && from.rfind("the AI", 0) == 0 && st.toldPack++ < 5)
        LOG_INFO("client tables: the icon %s.bmp from %s, %dx%d", file.c_str(), from.c_str(), r.w, r.h);
    if (!found && first && st.told++ < 20) LOG_INFO("client tables: the icon %s.bmp %s", file.c_str(), from.c_str());
    for (auto& [key, made] : r.sized)
        made.picture = r.argb.empty() ? panel::Picture{}
                                      : buffpanel::iconPicture(r.argb, r.w, r.h, true, key.first, made.radius);
    const double tookMs = qpc::nowMs() - readFrom;
    st.budget.spend(tookMs);
    const iconreads::From kind = from.rfind("the AI", 0) == 0 ? iconreads::From::Pack
                                 : found                      ? iconreads::From::Game
                                                              : iconreads::From::None;
    iconreads::read(st.burst, readFrom + tookMs, kind, tookMs, file + (found ? ".bmp from " : ".bmp ") + from);
}
}  // namespace

const panel::Picture* icon(const std::string& file, int side, float radius) {
    Icons& st = iconState();
    if (file.empty() || side <= 0) return nullptr;
    tellBurst(st);
    Read& r = st.reads[file];
    const ULONGLONG now = GetTickCount64();
    const bool due = dueNow(r, now);
    const double readFrom = due ? qpc::nowMs() : 0.0;
    if (due && !st.budget.allowed(readFrom)) {
        iconreads::waited(st.burst);
        st.queue.put(file);  // 3.0.25-beta.28: read ahead in the next frames (pumpIcons)
        if (++st.waited >= 20 && !st.waitTold) {
            st.waitTold = true;  // once a game: the icons' reads spread over the frames
            LOG_INFO("client tables: the icons' first reads kept to %.0f ms a frame - %u waited for the next frames",
                     kIconReadMs, st.waited);
        }
    } else if (due) {
        readIcon(st, file, r, now, readFrom);
    }
    if (r.argb.empty()) return nullptr;
    const auto key = std::make_pair(side, int(radius * 10));
    auto it = r.sized.find(key);
    if (it == r.sized.end())
        it = r.sized.emplace(key, Sized{radius, buffpanel::iconPicture(r.argb, r.w, r.h, true, side, radius)}).first;
    return &it->second.picture;
}

void pumpIcons() {
    Icons& st = iconState();
    if (!st.queue.size()) return;
    st.queue.pump([&st] { return st.budget.allowed(qpc::nowMs()); },
                  [&st](const std::string& file) {
                      Read& r = st.reads[file];
                      const ULONGLONG now = GetTickCount64();
                      if (dueNow(r, now)) readIcon(st, file, r, now, qpc::nowMs());  // not read meanwhile
                  });
    tellBurst(st);
}

std::string skillAegis(int id) {
    constexpr uint32_t kNames = 0x74B9AC;
    constexpr int kMostSkill = 0x3FD;
    static int known = -1;
    if (known < 0) {
        const uint32_t names = read32(kNames);
        known = names && readWords(read32(names + 4)) == "NV_BASIC" ? 1 : 0;
        if (!known) LOG_INFO("client tables: the game's skills' names are not where this build has them");
    }
    if (!known || id <= 0 || id >= kMostSkill) return "";
    const std::string aegis = readWords(read32(read32(kNames) + 4 * uint32_t(id)));
    return aegis.rfind("Skill not defined", 0) == 0 ? "" : aegis;  // 3.0.11-beta.228: its words for one it has not
}

std::string skillWords(const std::string& aegis, unsigned codePage) {
    const auto& names = skillNames();
    const auto n = names.find(aegis);
    return n != names.end() ? utf8Of(widened(hotbar::spaced(n->second), codePage)) : aegis;
}

std::string skillTitle(int id, unsigned codePage) {
    const std::string words = skillWords(skillAegis(id), codePage);
    if (!words.empty()) return words;
    const char* server = skillinfo::name(id);
    return server && *server ? server : "#" + std::to_string(id);
}

const panel::Picture* itemIcon(int id, int side, float radius) {
    const auto& files = itemFiles();
    const auto f = files.find(std::to_string(id));
    return f == files.end() ? nullptr : icon(f->second, side, radius);
}

std::string itemWords(int id, bool identified, unsigned codePage) {
    const std::string key = std::to_string(id);
    std::string words;
    if (!identified) {
        const auto& unknown = unknownNames();
        const auto u = unknown.find(key);
        if (u != unknown.end()) words = u->second;
    }
    if (words.empty()) {
        const auto& names = itemNames();
        const auto w = names.find(key);
        if (w != names.end()) words = w->second;
    }
    return words.empty() ? "#" + key : utf8Of(widened(hotbar::spaced(words), codePage));
}

}  // namespace uagfx::win::clienttables
