#include "win/gpu/ai_textures.hpp"

#include <d3dcompiler.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>

#include "core/ai/black_key.hpp"
#include "core/ai/file_groups.hpp"
#include "core/ai/groups.hpp"
#include "core/ai/recolour.hpp"
#include "core/ai/shader_set.hpp"
#include "core/ai/texture_cache.hpp"
#include "core/ai/vram.hpp"
#include "core/layout.hpp"
#include "core/shader_cache.hpp"
#include "core/sprite_exe.hpp"
#include "core/webp_image.hpp"
#include "win/gpu/impl.hpp"
#include "win/gpu/shader_compile.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/threads.hpp"

namespace uagfx::gpu {

// 2.2.1: aiKindsShown's bits (core/config.hpp) are the kinds' numbers
static_assert(int(ai::Kind::Ground) == 0 && int(ai::Kind::Objects) == 1 && int(ai::Kind::Sprites) == 2 &&
                  int(ai::Kind::Effects) == 3 && int(ai::Kind::Icons) == 4,
              "the kinds' bits");
namespace {

constexpr int kNetScale = 4;  // every network enlarges 4 times; a result of twice the size is its first mip level
constexpr size_t kKeptLimit = size_t(512) << 20;
// 0.14.1: the interface's big pictures - the loading screen and the login's backgrounds are one texture of 1024 a
// side (the picture in its top left corner); (0.17) from 128 a side - a map's sign. A window's tiles (crisp text
// draws them from its twins) and the letters are not taken.
constexpr int kUiPictureSide = 128;
constexpr int kUiPictureMax = 1024;
constexpr int kTrimSide = 512;  // past this a picture's network buffers are freed once it is done
// 3.0.27-beta.74: the pictures' one buffer (work_) - a texture of 1024x1024 with its levels is 5.6 MB; past the most
// a picture has its own
constexpr UINT64 kWorkLeast = 1ull << 20, kWorkMost = 16ull << 20;
constexpr int kPlainLeast = 24 * 24;  // 3.0.28-beta.50: a smaller piece by the processor, no pass for it
// 0.48: the pictures made go into the texture pack at once; its index and directory after this much or 30 seconds.
constexpr size_t kBatchBytes = size_t(32) << 20;

// 3.0.2-beta.7: the log's times by QueryPerformanceCounter - GetTickCount64 moves in 15.6 ms steps
int64_t clockNow() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}

double msBetween(int64_t from, int64_t to) {
    static const double perMs = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return double(f.QuadPart) / 1000.0;
    }();
    return double(to - from) / perMs;
}

// The pictures' times by what they are (loadTimes_)
enum LoadKind { kLoadFrames, kLoadIcons, kLoadWorld, kLoadUi };
const char* const kLoadKindNames[4] = {"sprite frames", "icons", "the world's textures", "the interface's"};
constexpr int kMadeQuality = 92;  // WebP of the pictures made in the game: the builder's "balanced"
constexpr UINT kAiConstants = 0, kAiWeights = 1, kAiU0 = 2, kAiU1 = 3, kAiU2 = 4;  // root parameters

UINT64 alignUp64(UINT64 v, UINT64 a) { return (v + a - 1) / a * a; }

ID3D12Resource* buffer(ID3D12Device* device, D3D12_HEAP_TYPE type, UINT64 size, D3D12_RESOURCE_STATES state,
                       bool uav) {
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = type;
    D3D12_RESOURCE_DESC d{};
    d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    d.Width = size;
    d.Height = 1;
    d.DepthOrArraySize = 1;
    d.MipLevels = 1;
    d.SampleDesc.Count = 1;
    d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    d.Flags = uav ? D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS : D3D12_RESOURCE_FLAG_NONE;
    ID3D12Resource* r = nullptr;
    if (FAILED(device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, state, nullptr, __uuidof(ID3D12Resource),
                                               reinterpret_cast<void**>(&r))))
        return nullptr;
    return r;
}

struct AiConstants {
    uint32_t v[16] = {};
};

}  // namespace

AiTextures::~AiTextures() {
    writeSeen();  // 2.3: the last map's report
    if (changedEvent_) CloseHandle(changedEvent_);
    if (ready_) {
        finishReadbacks();  // the renderer waited for the GPU: the last results go into the pack too
        logNow(true);
    }
    if (ioThread_) {
        EnterCriticalSection(&ioLock_);
        ioStop_ = true;
        LeaveCriticalSection(&ioLock_);
        SetEvent(ioWake_);
        WaitForSingleObject(ioThread_, 15000);  // the last pictures and the index go into the pack
        CloseHandle(ioThread_);
    }
    if (decodeLockMade_) {  // 3.0.2-beta.10: what is left undecoded is not wanted any more
        EnterCriticalSection(&decodeLock_);
        decodeStop_ = true;
        LeaveCriticalSection(&decodeLock_);
        WakeAllConditionVariable(&decodeReady_);
        for (HANDLE h : decoders_) {
            WaitForSingleObject(h, 5000);
            CloseHandle(h);
        }
        DeleteCriticalSection(&decodeLock_);
    }
    if (ioWake_) CloseHandle(ioWake_);
    if (ioLockMade_) DeleteCriticalSection(&ioLock_);
    if (writerMutex_) {
        if (writable_) ReleaseMutex(writerMutex_);
        CloseHandle(writerMutex_);
    }
    for (Readback& r : readbacks_) releaseCom(r.buffer);
    releaseCom(conv_);
    releaseCom(shuffle_);
    releaseCom(mip_);
    releaseCom(bc7_);
    releaseCom(plain_);
    releaseCom(alpha_);
    releaseCom(place_);
    releaseCom(root_);
    releaseCom(work_);
    releaseCom(blocks_);
    releaseCom(scratch_);
    for (auto& n : nets_) releaseCom(n->weights);
    releaseCom(planes_);
    releaseCom(feat_[0]);
    releaseCom(feat_[1]);
}

namespace {

bool loadModel(const std::string& path, ai::Model& m, std::string& error) {
    std::ifstream f(path, std::ios::binary);
    std::vector<uint8_t> file((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (file.empty()) {
        error = "no model " + path + " (update.bat installs it)";
        return false;
    }
    return ai::parseModel(file, m, error);
}

// 1.6: whether a group's pictures are on - 2.5.28: as the pack's (core/ai/pack_models.hpp's groupOn, which needs
// pack_build.hpp: its "interface" a macro of Windows' headers here) - the world's ground by the ground's box, its
// models by the objects', the interface's by the icons'.
bool groupOn(const AiSettings& s, ai::Group g) {
    switch (ai::familyOf(g)) {
        case ai::Family::World: return ai::sectionOf(g) == 0 ? s.ground : s.objects;
        case ai::Family::Monsters: return s.monsters;
        case ai::Family::Players: return s.players;
        case ai::Family::Npcs: return s.npcs;
        case ai::Family::Items: return s.items;
        case ai::Family::Effects: return s.effects;
        case ai::Family::Icons:
        case ai::Family::Screens: return s.icons;
    }
    return false;
}

}  // namespace

bool AiTextures::loadNet(const std::string& dir, const std::string& token, int denoise, Net& net,
                         std::string& error) {
    net.token = token;
    net.name = ai::modelFile(token);
    if (ai::rrdbModel(token)) {  // 1.5: Real-ESRGAN's RRDBNet for drawn pictures; 2.5.27: Game AI 2.0's ESRGAN
        std::ifstream f(dir + net.name + ".bin", std::ios::binary);
        const std::vector<uint8_t> file((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (file.empty()) {
            // 2.15: every model comes apart from the package now
            error = "no model " + dir + net.name +
                    ".bin (the settings app brings it: an update with the AI textures on, or the AI textures page)";
            return false;
        }
        if (!ai::parseRrdb(file, net.rrdbModel, error)) return false;
        net.rrdb = true;
        net.model = net.rrdbModel.net;
        net.program = ai::rrdbProgram(net.rrdbModel);
        return true;
    }
    if (!loadModel(dir + net.name + ".bin", net.model, error)) return false;
    if (net.model.scale != kNetScale) {
        error = net.name + " does not enlarge 4 times";
        return false;
    }
    // The general model's denoise strength: mixed with its weak-denoise twin (0.11.2 and older: the model alone,
    // 100 - sand came out flat). The anime model has no twin.
    if (token == "general") net.denoise = std::clamp(denoise, 0, 100);
    if (net.denoise < 100) {
        ai::Model weak, mixed;
        std::string why;
        if (loadModel(dir + weakName_ + ".bin", weak, why) && ai::mixModels(net.model, weak, net.denoise, mixed, why)) {
            net.model = std::move(mixed);
        } else {
            LOG_ERROR("AI textures: %s; the model alone, denoise 100%%", why.c_str());
            net.denoise = 100;
        }
    }
    return true;
}

int AiTextures::netOfToken(const std::string& dir, const std::string& token, std::string& error) {
    for (size_t i = 0; i < nets_.size(); ++i)
        if (nets_[i]->token == token) return int(i);
    auto net = std::make_unique<Net>();
    if (!loadNet(dir, token, settings_.denoise, *net, error)) return -1;
    if (!net->rrdb) features_ = std::max(features_, net->model.features);
    nets_.push_back(std::move(net));
    return int(nets_.size()) - 1;
}

bool AiTextures::start(const std::string& gameDir, const AiSettings& s, std::string& error) {
    settings_ = s;
    targetMs_ = std::clamp(double(s.budget), 0.5, 20.0);
    scale_ = s.scale == 2 ? 2 : 4;
    minSide_ = std::min(s.minSize, s.maxSize);
    maxSide_ = std::max(s.minSize, s.maxSize);
    ahead_ = s.ahead;
    generate_ = s.generate;
    seenDir_ = gameDir + "\\uaro-graphics\\seen";  // 2.3
    const std::string dir = gameDir + "\\uaro-graphics\\ai\\";
    const int64_t began = clockNow();  // 3.0.2-beta.7: each step timed, a line at the end
    ai::Steps steps;
    int64_t at = began;
    const auto step = [&](const char* name) {
        const int64_t now = clockNow();
        steps.add(name, msBetween(at, now));
        at = now;
    };
    bool anyKind = false;
    for (int k = 0; k < ai::kKinds; ++k)
        if (aiKind(s, k)) kindOn_[k] = anyKind = true;
    // 1.6: a network for each group that is on, by its own model (the pack's pictures only: none is loaded).
    for (int g = 0; generate_ && g < ai::kGroups; ++g) {
        if (!groupOn(s, ai::Group(g))) continue;
        groupNet_[g] = netOfToken(dir, s.modelFor(ai::Group(g)), error);
        if (groupNet_[g] < 0) return false;
    }
    if (generate_ && s.smallPictures && (smallNet_ = netOfToken(dir, s.smallModel, error)) < 0) return false;  // 1.6.3
    if (generate_) step("the networks loaded");
    if (!anyKind) {
        error = "no kind of texture is chosen (the AI textures page)";
        return false;
    }
    at = clockNow();
    if (!createGpu(error, generate_, &steps)) return false;
    at = clockNow();
    const ULONGLONG t0 = GetTickCount64();
    for (size_t i = 0; i < nets_.size(); ++i)
        if (!selfTest(int(i), error)) return false;
    const ULONGLONG tested = GetTickCount64() - t0;
    if (!nets_.empty()) step("the self-test");
    // 0.42: the texture pack - read by the I/O thread, looked up here; 0.48: the only place of the pictures.
    packPath_ = win::ourFile(gameDir, layout::File::Pack);  // 2.8: uaro-graphics\textures
    // 3.0.18-beta.249 (the owner: «давай» - reports without the missing pictures): their copies of earlier runs
    win::dropFolder(gameDir + "\\uaro-graphics\\missing", "*.bmp");
    const bool packThere = GetFileAttributesA(packPath_.c_str()) != INVALID_FILE_ATTRIBUTES;
    // 3.0.2-beta.9 (the client build session: the game waited for this before its first picture): the pack's pictures
    // alone - the pack opens on the I/O thread alongside the game, what comes meanwhile waits for it (packOpened); a
    // generating game opens it here, its writer goes on from what it read
    const bool alongside = !generate_ && s.enabled;
    std::string indexFile;
    if (alongside) {
        packPending_ = true;
        pictures_ = std::make_unique<ai::ReadyPictures>(s);  // none until the pack is there
    } else {
        std::string packError;
        // 1.5.8: with the pack's pictures off ([ai] enabled = 0, generate = 1) the pack stays closed: all made anew.
        if (s.enabled && !pack_->open(packPath_, packError) && packThere)
            LOG_ERROR("AI textures: the texture pack cannot be read (%s)", packError.c_str());
        step("the pack opened");
        if (!pack_->isOpen() && !generate_) {
            error = "no texture pack (uaro-graphics\\textures\\uaro-textures.zip) - it comes with the full client; "
                    "its builder is on the Texture pack page of the settings";
            return false;
        }
        std::vector<uint8_t> index;
        if (pack_->isOpen() && !pack_->read(pack::kIndexName, index)) index.clear();
        indexFile.assign(index.begin(), index.end());
        step("its index read");
        // the I/O thread's from its start on: written with the pictures made; 2.3: what each was made from ('+', a
        // line a picture) only when this game writes the index again (generating) - else tens of MB for nothing
        index_ = pack::parseIndexFile(indexFile, generate_);
        step("its index taken");
        pictures_ = std::make_unique<ai::ReadyPictures>(s);
        const std::shared_ptr<const pack::Reader> reader = pack_;
        pictures_->addPack([reader](const std::string& name) { return reader->has(name); }, indexFile);
        step("its pictures listed");
    }
    changedEvent_ = CreateEventA(nullptr, FALSE, FALSE, studio::kChangedEvent);  // 2.3: uaRO Studio's
    // The copies' share of the video memory.
    systemBudget_ = systemMemory(nullptr);
    vramBudget_ = ai::copiesBudget(systemBudget_);
    compress_ = ai::compressed(settings_.compress, systemBudget_);  // 3.0.28-beta.7
    // 0.48: the pictures made go into the pack - one writer at a time (its builder, or a game), and only into a pack
    // that reads as one (a writer goes on after its last picture: anything else would be cut away).
    if (generate_) {
        writerMutex_ = CreateMutexA(nullptr, FALSE, pack::kWriterMutex);
        writable_ = s.enabled && writerMutex_ && WaitForSingleObject(writerMutex_, 0) == WAIT_OBJECT_0;
        if (writable_ && packThere && !pack_->isOpen()) {
            ReleaseMutex(writerMutex_);
            writable_ = false;
        }
    }
    InitializeCriticalSection(&ioLock_);
    ioLockMade_ = true;
    ioWake_ = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    startedAt_ = began;
    // 3.0.2-beta.10: the decoding pool, before the I/O thread that feeds it (none made: it decodes them itself)
    InitializeCriticalSection(&decodeLock_);
    InitializeConditionVariable(&decodeReady_);
    decodeLockMade_ = true;
    SYSTEM_INFO system{};
    GetSystemInfo(&system);
    const int workers = std::clamp(int(system.dwNumberOfProcessors) / 2, 1, 8);
    for (int i = 0; ioWake_ && i < workers; ++i)
        if (HANDLE h = win::startThread("texture decoder", decodeMain, this, win::Threw::Again)) {
            SetThreadPriority(h, THREAD_PRIORITY_BELOW_NORMAL);  // the game first
            decoders_.push_back(h);
        }
    if (alongside && ioWake_) {  // 3.0.2-beta.9: the I/O thread's first
        IoRequest open;
        open.type = IoRequest::Open;
        request(std::move(open));
    }
    ioThread_ = ioWake_ ? win::startThread("texture pack reader", ioMain, this, win::Threw::Again) : nullptr;
    if (!ioThread_) {
        error = "no thread for the texture pack";
        return false;
    }
    ready_ = true;
    std::string kinds;  // 1.6: by group, each with its own model
    for (int g = 0; g < ai::kGroups; ++g) {
        const Net* n = groupNet_[g] >= 0 ? nets_[size_t(groupNet_[g])].get() : nullptr;
        kinds += std::string(g ? ", " : "") + ai::groupName(ai::Group(g)) + " " +
                 (n ? n->name : groupOn(s, ai::Group(g)) ? std::string("ready ones") : std::string("off"));
        if (n && n->token == "general") kinds += " (denoise " + std::to_string(n->denoise) + "%)";
    }
    const std::string making =
        !generate_ ? std::string("making none (the pack's pictures only)")
                   : "making new ones in the game, self-test passed in " + std::to_string(tested) + " ms, " +
                         (writable_    ? "written into uaro-textures.zip"
                          : !s.enabled ? "not kept: the pack's pictures are off - all made anew, the pack untouched"
                                       : "not kept: the pack is being written by its builder or another game, or "
                                         "cannot be read");
    LOG_INFO("AI textures: on - %s; x%d, textures %d-%d, ahead %s; %s; the pack's pictures decoded by %zu threads",
             kinds.c_str(), scale_, minSide_, maxSide_, ahead_ ? "on" : "off", making.c_str(),
             decoders_.empty() ? size_t(1) : decoders_.size());
    if (alongside)
        LOG_INFO("AI textures: the texture pack uaro-textures.zip opens alongside the game");
    else if (pack_->isOpen())
        logPack("");
    else if (!s.enabled)
        LOG_INFO("AI textures: the texture pack is not read - its pictures are off, the network makes them all");
    else
        LOG_INFO("AI textures: no texture pack (uaro-graphics\\textures\\uaro-textures.zip) yet");
    WIN32_FILE_ATTRIBUTE_DATA old{};
    if (GetFileAttributesExA((gameDir + "\\upscaled.grf").c_str(), GetFileExInfoStandard, &old))
        LOG_INFO("AI textures: upscaled.grf (%llu MB) is not used any more - the Ready textures page of the settings "
                 "deletes it",
                 static_cast<unsigned long long>((uint64_t(old.nFileSizeHigh) << 32 | old.nFileSizeLow) >> 20));
    LOG_INFO("AI textures: the copies keep to %llu MB of video memory (the system gives the game %llu MB)%s",
             static_cast<unsigned long long>(vramBudget_ >> 20), static_cast<unsigned long long>(systemBudget_ >> 20),
             compress_ ? "; the ones with nothing see-through kept compressed (BC7, a quarter)" : "");
    LOG_INFO("AI textures: started in %.0f ms - %s%s", msBetween(began, clockNow()), steps.line().c_str(),
             alongside ? "" : (" (the index " + std::to_string(indexFile.size() >> 10) + " KB)").c_str());
    return true;
}

// The pack's line: its pictures, the keys its index knows ahead, the pictures of a lower texture detail.
void AiTextures::logPack(const std::string& how) const {
    LOG_INFO("AI textures: the texture pack uaro-textures.zip has %u pictures (%u keys known ahead, %u of a lower "
             "texture detail)%s%s",
             static_cast<unsigned>(pack_->count() - (pack_->has(pack::kIndexName) ? 1 : 0)),
             static_cast<unsigned>(pictures_->ahead()), static_cast<unsigned>(pictures_->aliases()),
             pack_->recovered() ? " - cut short, read by its pictures' headers, without its index" : "", how.c_str());
}

// 3.0.2-beta.9, the I/O thread's first request: the pack opened, its index read and taken (index_ is this thread's),
// its pictures listed - handed over to the game's thread (packOpened) with its steps' times.
void AiTextures::openPack(IoResult& res) {
    ai::Steps steps;
    int64_t at = clockNow();
    const auto step = [&](const char* name) {
        const int64_t now = clockNow();
        steps.add(name, msBetween(at, now));
        at = now;
    };
    res.opened = true;
    res.reloaded = std::make_shared<pack::Reader>();
    std::string why;
    if (!res.reloaded->open(packPath_, why)) {
        if (GetFileAttributesA(packPath_.c_str()) != INVALID_FILE_ATTRIBUTES) res.name = why;
        return;
    }
    step("the pack opened");
    std::vector<uint8_t> index;
    if (!res.reloaded->read(pack::kIndexName, index)) index.clear();
    const std::string text(index.begin(), index.end());
    std::vector<uint8_t>().swap(index);
    step("its index read");
    index_ = pack::parseIndexFile(text, generate_);
    step("its index taken");
    res.pictures = std::make_unique<ai::ReadyPictures>(settings_);
    const std::shared_ptr<const pack::Reader> reader = res.reloaded;
    res.pictures->addPack([reader](const std::string& name) { return reader->has(name); }, text);
    step("its pictures listed");
    res.text = steps.line() + " (the index " + std::to_string(text.size() >> 10) + " KB)";
    res.ok = true;
}

// 3.0.2-beta.9: the pack the I/O thread opened, in place; what came meanwhile looked up now - the textures drawn,
// then those its index knows ahead, the sprite frames still in their caches, the icons.
void AiTextures::packOpened(IoResult& r) {
    packPending_ = false;
    if (!r.ok) {
        if (!r.name.empty()) LOG_ERROR("AI textures: the texture pack cannot be read (%s)", r.name.c_str());
        LOG_ERROR("AI textures: no texture pack (uaro-graphics\\textures\\uaro-textures.zip) - it comes with the full "
                  "client; its builder is on the Texture pack page of the settings; they stay off");
        turnOff();
        return;
    }
    EnterCriticalSection(&ioLock_);
    pack_ = r.reloaded;
    LeaveCriticalSection(&ioLock_);
    pictures_ = std::move(r.pictures);
    char how[96];
    std::snprintf(how, sizeof how, " - opened alongside the game, %.1f s after the start",
                  msBetween(startedAt_, clockNow()) / 1000.0);
    logPack(how);
    LOG_INFO("AI textures: the texture pack's steps - %s", r.text.c_str());
    size_t textures = 0, frames = 0;
    const size_t icons = waitingIcons_.size();
    for (auto& e : items_) {  // drawn: their turn first
        Item& item = e.second;
        if (item.state != Item::Kept || !item.waits) continue;
        item.waits = false;
        begin(e.first, item, item.kind, false);
        ++textures;
    }
    for (auto& e : items_) {  // known ahead
        Item& item = e.second;
        ai::Kind kind = ai::Kind::None;
        if (item.state != Item::Kept || item.argb.empty() || !pictures_->knownKind(item.key, kind)) continue;
        begin(e.first, item, kind, true);
        ++textures;
    }
    std::deque<WaitingCell> cells;
    cells.swap(waitingCells_);
    for (WaitingCell& c : cells) {  // the frames the game has not written over since
        if (!pictures_->anyCells() || !cellCurrent(c.job)) continue;
        lookUpCell(std::move(c.job), std::move(c.pixels), std::move(c.own), c.seen);
        ++frames;
    }
    std::vector<Job> waiting;
    waiting.swap(waitingIcons_);
    for (Job& j : waiting) lookUpIcon(std::move(j));
    LOG_INFO("AI textures: meanwhile %zu textures, %zu sprite frames and %zu icons came - looked up now", textures,
             frames, icons);
}

void AiTextures::turnOff() {
    for (const auto& a : atlases_) dropAi(a.first);  // their copies hold the game's frames, written no more
    atlases_.clear();
    items_.clear();
    keptBytes_ = 0;
    waitingCells_.clear();
    for (const Job& j : waitingIcons_)  // the driver keeps its own (xBR's)
        if (m_.iconSink) m_.iconSink(m_.iconContext, j.iconKey, 0, 0, nullptr);
    waitingIcons_.clear();
    ready_ = false;
}

uint64_t AiTextures::systemMemory(uint64_t* used) const {
    if (used) *used = 0;
    if (!m_.factory || !m_.device) return 0;
    IDXGIAdapter3* adapter = nullptr;
    if (FAILED(m_.factory->EnumAdapterByLuid(m_.device->GetAdapterLuid(), __uuidof(IDXGIAdapter3),
                                             reinterpret_cast<void**>(&adapter))))
        return 0;
    DXGI_QUERY_VIDEO_MEMORY_INFO info{};
    const bool ok = SUCCEEDED(adapter->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info));
    adapter->Release();
    if (!ok) return 0;
    if (used) *used = info.CurrentUsage;
    return info.Budget;
}

// 0.44: over the budget, the copies of the textures not drawn for longest (two seconds and more) go.
void AiTextures::putAwayOld() {
    if (!vramBudget_ || aiBytes_ <= vramBudget_ || frame_ - lastPutAway_ < 30) return;
    lastPutAway_ = frame_;
    std::vector<ai::Copy> copies;
    for (const auto& e : items_)
        if (e.second.state == Item::Done && e.second.bytes)
            copies.push_back({e.first, e.second.bytes, e.second.lastUse});
    for (uint32_t id : ai::putAway(copies, aiBytes_, vramBudget_, frame_, 120)) {
        const auto it = items_.find(id);
        if (it == items_.end()) continue;
        dropAi(id);
        it->second.state = Item::Away;
        it->second.how = uint8_t(studio::How::Budget);  // 2.3: the game's texture until it is back
        ++putAway_;
    }
}

void AiTextures::bringBack(uint32_t id, Item& item) {
    item.later = false;
    // Its picture as it was found the first time (its key's, a whole texture's of a lower detail, or a .jpg's by its
    // likeness - its pixels are gone by now): put away, it was in the pack or written there.
    if (item.name.empty()) {
        item.state = Item::Skipped;
        return;
    }
    item.state = Item::Waiting;
    item.loading = true;
    requestPacked(id, item.name, item.width, item.height, Job(), 1, item.shown);
    ++broughtBack_;
}

bool AiTextures::startForPack(const std::string& gameDir, const AiSettings& s, std::string& error) {
    settings_ = s;
    scale_ = 4;
    generate_ = true;
    const std::string dir = gameDir + "\\uaro-graphics\\ai\\";
    for (int k = 0; k < ai::kKinds; ++k) kindOn_[k] = true;
    // 1.6: every group by its own model (the builder makes what its kinds' boxes chose)
    for (int g = 0; g < ai::kGroups; ++g) {
        groupNet_[g] = netOfToken(dir, s.modelFor(ai::Group(g)), error);
        if (groupNet_[g] < 0) return false;
    }
    if (s.smallPictures && (smallNet_ = netOfToken(dir, s.smallModel, error)) < 0) return false;  // 1.6.3
    if (!createGpu(error, true)) return false;
    for (size_t i = 0; i < nets_.size(); ++i)
        if (!selfTest(int(i), error)) return false;
    ready_ = true;
    return true;
}

bool AiTextures::startForStudio(const std::string& gameDir, std::string& error) {
    scale_ = 4;
    generate_ = true;
    modelDir_ = gameDir + "\\uaro-graphics\\ai\\";
    for (int k = 0; k < ai::kKinds; ++k) kindOn_[k] = true;
    if (!createGpu(error, true)) return false;  // no network yet: the pipelines alone
    ready_ = true;
    return true;
}

int AiTextures::netForModel(const std::string& token, int denoise, std::string& error) {
    if (!ai::validModel(token)) {
        error = "no such model: " + token;
        return -1;
    }
    const int d = denoise < 0 ? settings_.denoise : std::min(denoise, 100);
    for (size_t i = 0; i < nets_.size(); ++i)
        if (nets_[i]->token == token && (token != "general" || nets_[i]->denoise == d)) return int(i);
    auto net = std::make_unique<Net>();
    if (!loadNet(modelDir_, token, d, *net, error)) return -1;
    if (!net->rrdb) features_ = std::max(features_, net->model.features);
    if (!uploadWeights(*net, error)) return -1;
    nets_.push_back(std::move(net));
    const int at = int(nets_.size()) - 1;
    if (!selfTest(at, error)) {
        releaseCom(nets_.back()->weights);  // the self-test waited for the card: nothing uses them
        nets_.pop_back();
        return -1;
    }
    return at;
}

bool AiTextures::enlarge(int net, const uint32_t* argb, int w, int h, uint32_t border, std::vector<uint32_t>& out,
                         std::string& error) {
    if (net < 0 || size_t(net) >= nets_.size() || w <= 0 || h <= 0) {
        error = "no network for it";
        return false;
    }
    if (nets_[size_t(net)]->rrdb) return enlargeRrdb(net, argb, w, h, border, out, error);  // 1.5.5
    const ai::Model& model = nets_[size_t(net)]->model;
    Job j;
    j.net = net;
    j.width = w;
    j.height = h;
    j.border = border;
    j.pixels.assign(argb, argb + size_t(w) * size_t(h));
    j.alpha = ai::hasTransparency(j.pixels.data(), w, h);
    const int ow = w * kNetScale, oh = h * kNetScale;
    std::vector<Level> levels;
    UINT64 bytes = 0;
    layout(ow, oh, levels, bytes);
    if (!ensureBuffers(w, h) || !m_.begin() || !uploadInput(j)) {
        error = "no GPU memory for a " + std::to_string(w) + "x" + std::to_string(h) + " picture";
        return false;
    }
    computeBound_ = false;
    for (j.conv = 0; size_t(j.conv) < model.convs.size();) runBand(j, 1e18);
    ID3D12Resource* image =
        buffer(m_.device, D3D12_HEAP_TYPE_DEFAULT, bytes, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, true);
    const UINT64 pitch = levels[0].pitch;
    ID3D12Resource* back = buffer(m_.device, D3D12_HEAP_TYPE_READBACK, pitch * UINT64(oh),
                                  D3D12_RESOURCE_STATE_COPY_DEST, false);
    bool ok = image && back;
    if (ok) dispatchShuffle(j, image, levels[0]);
    if (ok && j.alpha) {  // the alpha's own pass, as in the game
        ok = uploadAlphaInput(j);
        if (ok) {
            for (j.conv = 0; size_t(j.conv) < model.convs.size();) runBand(j, 1e18);
            dispatchAlpha(j, image, levels[0]);
        }
    }
    if (ok) {
        D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        m_.transition(image, state, D3D12_RESOURCE_STATE_COPY_SOURCE);
        m_.list->CopyBufferRegion(back, 0, image, 0, pitch * UINT64(oh));
    }
    m_.waitIdle();
    computeBound_ = false;
    void* mapped = nullptr;
    ok = ok && !m_.lost && SUCCEEDED(back->Map(0, nullptr, &mapped));
    if (ok) {
        out.resize(size_t(ow) * size_t(oh));
        for (int y = 0; y < oh; ++y)
            std::memcpy(out.data() + size_t(y) * size_t(ow), static_cast<const uint8_t*>(mapped) + size_t(y) * pitch,
                        size_t(ow) * 4);
        back->Unmap(0, nullptr);
    }
    releaseCom(image);
    releaseCom(back);
    if (!ok) error = m_.lost ? "the graphics card was lost" : "no GPU memory for the picture";
    return ok;
}

bool AiTextures::enlargeRrdb(int net, const uint32_t* argb, int w, int h, uint32_t border,
                             std::vector<uint32_t>& out, std::string& error) {
    Job j;
    j.net = net;
    j.width = w;
    j.height = h;
    j.border = border;
    j.pixels.assign(argb, argb + size_t(w) * size_t(h));
    j.alpha = ai::hasTransparency(j.pixels.data(), w, h);
    if (!m_.begin()) {
        error = "the graphics card was lost";
        return false;
    }
    computeBound_ = false;
    // A 512x512 texture is over a trillion multiply-adds: submitted in parts, so that no list runs long enough for
    // Windows to take the card for hung.
    constexpr double kPerList = 1e11;
    double inList = 0;
    bool failed = false;
    while (!j.rrdbDone && !failed && !m_.lost) {
        inList += stepRrdb(j, 1e18, failed);
        if (inList >= kPerList && !j.rrdbDone && !failed) {
            m_.waitIdle();
            inList = 0;
            if (!m_.begin()) break;
            computeBound_ = false;
        }
    }
    const int oh = h * kNetScale, ow = w * kNetScale;
    ID3D12Resource* back = !failed && j.rrdbDone ? buffer(m_.device, D3D12_HEAP_TYPE_READBACK,
                                                          UINT64(j.levels[0].pitch) * UINT64(oh),
                                                          D3D12_RESOURCE_STATE_COPY_DEST, false)
                                                 : nullptr;
    if (back) {
        D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        m_.transition(j.image, state, D3D12_RESOURCE_STATE_COPY_SOURCE);
        m_.list->CopyBufferRegion(back, 0, j.image, 0, UINT64(j.levels[0].pitch) * UINT64(oh));
    }
    m_.waitIdle();
    computeBound_ = false;
    void* mapped = nullptr;
    const bool ok = back && !m_.lost && SUCCEEDED(back->Map(0, nullptr, &mapped));
    if (ok) {
        out.resize(size_t(ow) * size_t(oh));
        for (int y = 0; y < oh; ++y)
            std::memcpy(out.data() + size_t(y) * size_t(ow),
                        static_cast<const uint8_t*>(mapped) + size_t(y) * j.levels[0].pitch, size_t(ow) * 4);
        back->Unmap(0, nullptr);
    }
    releaseCom(back);
    releaseCom(j.image);
    if (!ok) error = m_.lost ? "the graphics card was lost" : "no GPU memory for the picture";
    return ok;
}

bool AiTextures::createGpu(std::string& error, bool network, ai::Steps* steps) {
    ID3D12Device* device = m_.device;
    const auto compileFn = m_.compiler ? reinterpret_cast<pD3DCompile>(
                                             reinterpret_cast<void*>(GetProcAddress(m_.compiler, "D3DCompile")))
                                       : nullptr;
    using SerializeFn = HRESULT(WINAPI*)(const D3D12_ROOT_SIGNATURE_DESC*, D3D_ROOT_SIGNATURE_VERSION, ID3DBlob**,
                                         ID3DBlob**);
    const auto serialize = reinterpret_cast<SerializeFn>(
        reinterpret_cast<void*>(GetProcAddress(m_.d3d12, "D3D12SerializeRootSignature")));
    if (!compileFn || !serialize) {
        error = "no shader compiler";
        return false;
    }
    D3D12_ROOT_PARAMETER p[5] = {};
    p[kAiConstants].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    p[kAiConstants].Constants.Num32BitValues = 16;
    p[kAiWeights].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    for (UINT i = 0; i < 3; ++i) {
        p[kAiU0 + i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_UAV;
        p[kAiU0 + i].Descriptor.ShaderRegister = i;
    }
    for (D3D12_ROOT_PARAMETER& q : p) q.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    D3D12_ROOT_SIGNATURE_DESC rd{};
    rd.NumParameters = 5;
    rd.pParameters = p;
    ID3DBlob* sig = nullptr;
    ID3DBlob* errors = nullptr;
    HRESULT hr = serialize(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &sig, &errors);
    if (SUCCEEDED(hr))
        hr = device->CreateRootSignature(0, sig->GetBufferPointer(), sig->GetBufferSize(),
                                         __uuidof(ID3D12RootSignature), reinterpret_cast<void**>(&root_));
    releaseCom(sig);
    releaseCom(errors);
    if (FAILED(hr)) {
        error = "compute root signature";
        return false;
    }
    const char* src = aiShaderSource();
    // 3.0.2-beta.8 (the client build session: all five compiled on every start, before the game's first picture):
    // the code compiled once is kept beside the renderer's own (core/shader_cache, its key the source).
    // 3.0.27-beta.77: the update brings them ready
    const std::string keptFile = layout::aiShadersBeside(m_.shaderCacheFile);
    const uint64_t key = shader_cache::keyOf(src);
    const std::vector<shader_cache::Shader> ready = shader_cache::ofKey(readShaders(m_.shaderReadyFile), key);
    std::vector<shader_cache::Shader> kept = shader_cache::ofKey(readShaders(keptFile), key);
    int readyTaken = 0, reused = 0, compiled = 0;
    std::vector<std::pair<std::string, double>> made;  // 3.0.2-beta.7: each shader's compile and pipeline
    const int64_t shadersFrom = clockNow();
    const auto pso = [&](const std::string& entry, ID3D12PipelineState*& out) {
        const int64_t from = clockNow();
        const auto in = [&](const std::vector<shader_cache::Shader>& all) -> const std::vector<uint8_t>* {
            bool safe = false;
            for (const shader_cache::Shader& s : all)
                if (shader_cache::matches(s, entry, "cs_5_0", safe) && !safe) return &s.code;
            return nullptr;
        };
        const std::vector<uint8_t>* code = in(ready);
        HRESULT r = S_OK;
        if (code) {
            ++readyTaken;
        } else if ((code = in(kept))) {
            ++reused;
        } else {
            ID3DBlob* cs = nullptr;
            ID3DBlob* msg = nullptr;
            r = compileFn(src, std::strlen(src), "uaro-graphics-ai.hlsl", nullptr, nullptr, entry.c_str(), "cs_5_0",
                          D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &cs, &msg);
            if (FAILED(r)) {
                error = "shader " + entry + ": " +
                        (msg ? std::string(static_cast<const char*>(msg->GetBufferPointer()), msg->GetBufferSize())
                             : std::string("compile failed"));
            } else {
                const auto* b = static_cast<const uint8_t*>(cs->GetBufferPointer());
                kept.push_back({entry, "cs_5_0", std::vector<uint8_t>(b, b + cs->GetBufferSize()), key});
                code = &kept.back().code;
                ++compiled;
            }
            releaseCom(cs);
            releaseCom(msg);
        }
        if (SUCCEEDED(r)) {
            D3D12_COMPUTE_PIPELINE_STATE_DESC d{};
            d.pRootSignature = root_;
            d.CS = {code->data(), code->size()};
            r = device->CreateComputePipelineState(&d, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&out));
            if (FAILED(r)) error = "pipeline " + entry;
        }
        made.emplace_back(entry, msBetween(from, clockNow()));
        return SUCCEEDED(r);
    };
    for (const std::string& entry : ai::shadersFor(network)) {
        ID3D12PipelineState*& out = entry == "ai_conv"      ? conv_
                                    : entry == "ai_shuffle" ? shuffle_
                                    : entry == "ai_mip"     ? mip_
                                    : entry == "ai_bc7"     ? bc7_
                                    : entry == "ai_plain"   ? plain_
                                    : entry == "ai_alpha"   ? alpha_
                                                            : place_;
        if (!pso(entry, out)) return false;
    }
    // the ones kept and not needed this time stay (a generating start's networks' shaders for the next one)
    if (compiled && !keptFile.empty()) {
        const std::vector<uint8_t> file = shader_cache::pack(kept);
        if (!win::writeFileAtomic(keptFile, file.data(), file.size()))
            LOG_INFO("AI textures: the shaders cannot be kept in %s - compiled again at the next start",
                     keptFile.c_str());
    }
    LOG_INFO("AI textures: shaders - %d ready with the update, %d kept from the last start, %d compiled, in %.0f ms",
             readyTaken, reused, compiled, msBetween(shadersFrom, clockNow()));
    if (steps) {
        steps->add("shaders", msBetween(shadersFrom, clockNow()));
        for (const auto& m : made) steps->addPart(m.first, m.second);
    }
    const int64_t weightsFrom = clockNow();
    for (auto& n : nets_)
        if (!uploadWeights(*n, error)) return false;
    if (steps && !nets_.empty()) steps->add("the weights", msBetween(weightsFrom, clockNow()));
    return true;
}

// The weights, once, into GPU memory.
bool AiTextures::uploadWeights(Net& net, std::string& error) {
    ID3D12Device* device = m_.device;
    const UINT64 bytes = UINT64(net.model.data.size()) * 4;
    net.weights = buffer(device, D3D12_HEAP_TYPE_DEFAULT, bytes, D3D12_RESOURCE_STATE_COPY_DEST, false);
    ID3D12Resource* staging = buffer(device, D3D12_HEAP_TYPE_UPLOAD, bytes, D3D12_RESOURCE_STATE_GENERIC_READ, false);
    void* mapped = nullptr;
    if (!net.weights || !staging || FAILED(staging->Map(0, nullptr, &mapped)) || !m_.begin()) {
        releaseCom(staging);
        error = "no memory for the network's weights";
        return false;
    }
    std::memcpy(mapped, net.model.data.data(), bytes);
    staging->Unmap(0, nullptr);
    m_.list->CopyBufferRegion(net.weights, 0, staging, 0, bytes);
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = net.weights;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
    b.Transition.StateAfter = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    m_.list->ResourceBarrier(1, &b);
    m_.waitIdle();  // submits too
    releaseCom(staging);
    return !m_.lost;
}

bool AiTextures::ensureBuffers(int width, int height) {
    const UINT64 n = UINT64(width) * UINT64(height);
    const UINT64 planes = n * 4 * 4, feat = n * UINT64(std::max(features_, 3 * kNetScale * kNetScale)) * 4;
    if (planes > planesBytes_) {
        if (planes_) m_.discard(planes_);
        planes_ = buffer(m_.device, D3D12_HEAP_TYPE_DEFAULT, planes, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, true);
        planesBytes_ = planes_ ? planes : 0;
        planesState_ = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
    }
    if (feat > featBytes_) {
        for (ID3D12Resource*& r : feat_) {
            if (r) m_.discard(r);
            r = buffer(m_.device, D3D12_HEAP_TYPE_DEFAULT, feat, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, true);
        }
        featBytes_ = feat_[0] && feat_[1] ? feat : 0;
    }
    return planes_ && feat_[0] && feat_[1] && planesBytes_ >= planes && featBytes_ >= feat;
}

void AiTextures::bindCompute() {
    if (computeBound_) return;
    m_.list->SetComputeRootSignature(root_);
    computeBound_ = true;
    m_.boundPipeline = nullptr;  // the next draw sets its pipeline again
}

void AiTextures::uavBarrier() {
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
    b.UAV.pResource = nullptr;
    m_.list->ResourceBarrier(1, &b);
}

bool AiTextures::uploadInput(const Job& job) {
    std::vector<float> planes;
    ai::prepareInput(job.pixels.data(), job.width, job.height, planes);
    const UINT64 bytes = UINT64(planes.size()) * 4;
    const Upload u = m_.allocUpload(bytes, 256);
    if (!u.cpu) return false;
    std::memcpy(u.cpu, planes.data(), bytes);
    m_.transition(planes_, planesState_, D3D12_RESOURCE_STATE_COPY_DEST);
    m_.list->CopyBufferRegion(planes_, 0, m_.slots[m_.slot].upload, u.offset, bytes);
    m_.transition(planes_, planesState_, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    return true;
}

bool AiTextures::uploadAlphaInput(const Job& job) {
    const size_t n = size_t(job.width) * size_t(job.height);
    std::vector<float> planes(n * 4);
    for (size_t i = 0; i < n; ++i) {
        const float a = (job.pixels[i] >> 24) >= 128 ? 1.0f : 0.0f;
        for (int c = 0; c < 4; ++c) planes[size_t(c) * n + i] = a;
    }
    const UINT64 bytes = UINT64(planes.size()) * 4;
    const Upload u = m_.allocUpload(bytes, 256);
    if (!u.cpu) return false;
    std::memcpy(u.cpu, planes.data(), bytes);
    m_.transition(planes_, planesState_, D3D12_RESOURCE_STATE_COPY_DEST);
    m_.list->CopyBufferRegion(planes_, 0, m_.slots[m_.slot].upload, u.offset, bytes);
    m_.transition(planes_, planesState_, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    return true;
}

bool AiTextures::startAlpha(Job& job) {
    UINT64 bytes = 0;
    layout(job.width * kNetScale, job.height * kNetScale, job.levels, bytes);
    job.image = buffer(m_.device, D3D12_HEAP_TYPE_DEFAULT, bytes, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, true);
    if (!job.image) return false;
    dispatchShuffle(job, job.image, job.levels[0]);  // the colour (and a bilinear alpha the next pass replaces)
    if (!uploadAlphaInput(job)) return false;
    job.phase = 1;
    job.conv = 0;
    job.row = 0;
    return true;
}

void AiTextures::dispatchAlpha(const Job& job, ID3D12Resource* image, const Level& level0) {
    AiConstants k;
    k.v[0] = uint32_t(job.width);
    k.v[1] = uint32_t(job.height);
    k.v[2] = level0.pitch / 4;
    k.v[3] = uint32_t(level0.at / 4);
    bindCompute();
    m_.list->SetPipelineState(alpha_);
    m_.list->SetComputeRoot32BitConstants(kAiConstants, 16, k.v, 0);
    const int last = int(nets_[size_t(job.net)]->model.convs.size()) - 1;
    m_.list->SetComputeRootUnorderedAccessView(kAiU0, feat_[last % 2]->GetGPUVirtualAddress());
    m_.list->SetComputeRootUnorderedAccessView(kAiU1, image->GetGPUVirtualAddress());
    m_.list->SetComputeRootUnorderedAccessView(kAiU2, planes_->GetGPUVirtualAddress());
    m_.list->Dispatch(UINT((job.width * kNetScale + 7) / 8), UINT((job.height * kNetScale + 7) / 8), 1);
    uavBarrier();
}

void AiTextures::trimBuffers() {
    const UINT64 normal = UINT64(kTrimSide) * UINT64(kTrimSide) * UINT64(features_) * 4;
    if (featBytes_ <= normal) return;
    for (ID3D12Resource*& r : feat_) {
        if (r) m_.discard(r);  // freed once this list has run
        r = nullptr;
    }
    if (planes_) m_.discard(planes_);
    planes_ = nullptr;
    featBytes_ = planesBytes_ = 0;
}

void AiTextures::dropJob() {
    if (job_ && job_->image) m_.discard(job_->image);  // freed once this list has run
    job_.reset();
    trimBuffers();
}

double AiTextures::runBand(Job& job, double budget) {
    const Net& net = *nets_[size_t(job.net)];
    const ai::Model& model = net.model;
    const ai::Model::Conv& c = model.convs[size_t(job.conv)];
    const double perRow = double(job.width) * c.out * c.in * 9;
    const double fits = budget / perRow;  // may be huge (the self-test runs all of it at once)
    const int rows = fits >= double(job.height) ? job.height : std::max(8, int(fits) / 8 * 8);
    const int end = std::min(job.row + rows, job.height);
    AiConstants k;
    k.v[0] = uint32_t(job.width);
    k.v[1] = uint32_t(job.height);
    k.v[2] = uint32_t(c.in);
    k.v[3] = uint32_t(c.out);
    k.v[4] = uint32_t(c.bias);
    k.v[5] = uint32_t(c.weight);
    k.v[6] = size_t(job.conv) < model.prelu.size() ? uint32_t(model.prelu[size_t(job.conv)]) : 0xFFFFFFFFu;
    k.v[7] = uint32_t(job.row);
    k.v[8] = uint32_t(end);
    // Past the edge: a world texture repeats, a sprite cell stands in nothing, an interface picture's edge goes on.
    k.v[9] = job.border;
    k.v[14] = k.v[15] = 0xFFFFFFFFu;  // nothing added (1.5: RRDB's steps add)
    bindCompute();
    m_.list->SetComputeRootShaderResourceView(kAiWeights, net.weights->GetGPUVirtualAddress());
    m_.list->SetPipelineState(conv_);
    m_.list->SetComputeRoot32BitConstants(kAiConstants, 16, k.v, 0);
    ID3D12Resource* in = job.conv == 0 ? planes_ : feat_[(job.conv - 1) % 2];
    m_.list->SetComputeRootUnorderedAccessView(kAiU0, in->GetGPUVirtualAddress());
    m_.list->SetComputeRootUnorderedAccessView(kAiU1, feat_[job.conv % 2]->GetGPUVirtualAddress());
    m_.list->SetComputeRootUnorderedAccessView(kAiU2, planes_->GetGPUVirtualAddress());
    m_.list->Dispatch(UINT((job.width + 7) / 8), UINT((end - job.row + 7) / 8), UINT((c.out + 15) / 16));
    uavBarrier();
    const double macs = perRow * (end - job.row);
    job.row = end;
    if (job.row >= job.height) {
        ++job.conv;
        job.row = 0;
    }
    return macs;
}

void AiTextures::layout(int width, int height, std::vector<Level>& levels, UINT64& bytes) const {
    levels.clear();
    bytes = 0;
    for (int w = width, h = height;; w = std::max(1, w / 2), h = std::max(1, h / 2)) {
        Level l;
        l.at = bytes;
        l.width = w;
        l.height = h;
        l.pitch = UINT(alignUp64(UINT64(w) * 4, D3D12_TEXTURE_DATA_PITCH_ALIGNMENT));
        levels.push_back(l);
        bytes = alignUp64(bytes + UINT64(l.pitch) * UINT64(h), D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
        if (w == 1 && h == 1) break;
    }
}

void AiTextures::dispatchShuffle(const Job& job, ID3D12Resource* image, const Level& level0) {
    AiConstants k;
    k.v[0] = uint32_t(job.width);
    k.v[1] = uint32_t(job.height);
    k.v[2] = level0.pitch / 4;
    k.v[3] = uint32_t(level0.at / 4);
    bindCompute();
    m_.list->SetPipelineState(shuffle_);
    m_.list->SetComputeRoot32BitConstants(kAiConstants, 16, k.v, 0);
    const int last = int(nets_[size_t(job.net)]->model.convs.size()) - 1;
    m_.list->SetComputeRootUnorderedAccessView(kAiU0, feat_[last % 2]->GetGPUVirtualAddress());
    m_.list->SetComputeRootUnorderedAccessView(kAiU1, image->GetGPUVirtualAddress());
    m_.list->SetComputeRootUnorderedAccessView(kAiU2, planes_->GetGPUVirtualAddress());
    m_.list->Dispatch(UINT((job.width * kNetScale + 7) / 8), UINT((job.height * kNetScale + 7) / 8), 1);
    uavBarrier();
}

void AiTextures::dispatchMips(ID3D12Resource* image, const std::vector<Level>& levels) {
    bindCompute();
    m_.list->SetPipelineState(mip_);
    m_.list->SetComputeRootUnorderedAccessView(kAiU0, image->GetGPUVirtualAddress());
    m_.list->SetComputeRootUnorderedAccessView(kAiU1, image->GetGPUVirtualAddress());
    m_.list->SetComputeRootUnorderedAccessView(kAiU2, image->GetGPUVirtualAddress());
    for (size_t i = 1; i < levels.size(); ++i) {
        const Level& s = levels[i - 1];
        const Level& d = levels[i];
        AiConstants k;
        k.v[0] = uint32_t(s.width);
        k.v[1] = uint32_t(s.height);
        k.v[2] = s.pitch / 4;
        k.v[3] = uint32_t(s.at / 4);
        k.v[4] = uint32_t(d.width);
        k.v[5] = uint32_t(d.height);
        k.v[6] = d.pitch / 4;
        k.v[7] = uint32_t(d.at / 4);
        m_.list->SetComputeRoot32BitConstants(kAiConstants, 16, k.v, 0);
        m_.list->Dispatch(UINT((d.width + 7) / 8), UINT((d.height + 7) / 8), 1);
        uavBarrier();
    }
}

// 3.0.28-beta.7: the levels from the `from`th on as BC7's blocks in blocks_, `made` where each lies; false when they
// cannot be (no memory, a side that is not whole blocks): the picture stays as it is
bool AiTextures::dispatchBlocks(ID3D12Resource* image, const std::vector<Level>& levels, size_t from,
                                std::vector<Level>& made) {
    made.clear();
    if (!bc7_ || from >= levels.size() || levels[from].width % 4 || levels[from].height % 4) return false;
    UINT64 bytes = 0;
    for (size_t i = from; i < levels.size(); ++i) {
        Level b;  // its sides in blocks
        b.at = bytes;
        b.width = (levels[i].width + 3) / 4;
        b.height = (levels[i].height + 3) / 4;
        b.pitch = UINT(alignUp64(UINT64(b.width) * 16, D3D12_TEXTURE_DATA_PITCH_ALIGNMENT));
        bytes = alignUp64(bytes + UINT64(b.pitch) * UINT64(b.height), D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
        made.push_back(b);
    }
    if (!blocks_ || bytes > blocksBytes_) {
        if (blocks_) m_.discard(blocks_);  // freed once this list has run
        blocksBytes_ = kWorkLeast / 4;
        while (blocksBytes_ < bytes) blocksBytes_ *= 2;
        blocks_ = buffer(m_.device, D3D12_HEAP_TYPE_DEFAULT, blocksBytes_, D3D12_RESOURCE_STATE_COMMON, true);
        blocksList_ = 0;
        if (!blocks_) return false;
    }
    if (blocksList_ != m_.listSerial) blocksState_ = D3D12_RESOURCE_STATE_COMMON, blocksList_ = m_.listSerial;
    m_.transition(blocks_, blocksState_, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    bindCompute();
    m_.list->SetPipelineState(bc7_);
    m_.list->SetComputeRootUnorderedAccessView(kAiU0, image->GetGPUVirtualAddress());
    m_.list->SetComputeRootUnorderedAccessView(kAiU1, image->GetGPUVirtualAddress());
    m_.list->SetComputeRootUnorderedAccessView(kAiU2, blocks_->GetGPUVirtualAddress());
    for (size_t i = 0; i < made.size(); ++i) {
        const Level& s = levels[from + i];
        const Level& d = made[i];
        AiConstants k;
        k.v[0] = uint32_t(s.width);
        k.v[1] = uint32_t(s.height);
        k.v[2] = s.pitch / 4;
        k.v[3] = uint32_t(s.at / 4);
        k.v[4] = uint32_t(d.width);
        k.v[5] = uint32_t(d.height);
        k.v[6] = d.pitch / 4;
        k.v[7] = uint32_t(d.at / 4);
        m_.list->SetComputeRoot32BitConstants(kAiConstants, 16, k.v, 0);
        m_.list->Dispatch(UINT((d.width + 7) / 8), UINT((d.height + 7) / 8), 1);
    }
    m_.transition(blocks_, blocksState_, D3D12_RESOURCE_STATE_COPY_SOURCE);
    return true;
}

bool AiTextures::ensureWork(UINT64 bytes) {
    if (!work_ || bytes > workBytes_) {
        if (work_) m_.discard(work_);  // freed once this list has run
        workBytes_ = kWorkLeast;
        while (workBytes_ < bytes) workBytes_ *= 2;
        work_ = buffer(m_.device, D3D12_HEAP_TYPE_DEFAULT, workBytes_, D3D12_RESOURCE_STATE_COMMON, true);
        workList_ = 0;
    }
    if (workList_ != m_.listSerial) workState_ = D3D12_RESOURCE_STATE_COMMON, workList_ = m_.listSerial;
    return work_ != nullptr;
}

ID3D12Resource* AiTextures::makeImage(Job& job, std::vector<Level>& levels, std::vector<Level>* blocks) {
    if (job.image) {  // the colour's pass filled it: the alpha's now, then its mip levels
        ID3D12Resource* image = job.image;
        job.image = nullptr;
        levels = job.levels;
        m_.discard(image);  // freed once this list has run
        D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        if (!job.rrdbDone) dispatchAlpha(job, image, levels[0]);  // 1.5: RRDB's tiles placed the alpha too
        dispatchMips(image, levels);
        m_.transition(image, state, D3D12_RESOURCE_STATE_COPY_SOURCE);
        return image;
    }
    // A network's picture is 4 times the game's texture; one from the pack is the result's size already.
    const int full = job.loaded ? scale_ : kNetScale;
    const int w = job.width * full, h = job.height * full;
    UINT64 bytes = 0;
    layout(w, h, levels, bytes);
    ID3D12Resource* image = nullptr;
    D3D12_RESOURCE_STATES itsOwn = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
    const bool inWork = bytes <= kWorkMost;  // 3.0.27-beta.74; a loading screen's in one of its own
    if (inWork) {
        if (ensureWork(bytes)) image = work_;
    } else {
        image = buffer(m_.device, D3D12_HEAP_TYPE_DEFAULT, bytes, itsOwn, true);
        m_.discard(image);  // freed once this list has run
    }
    if (!image) return nullptr;
    D3D12_RESOURCE_STATES& state = inWork ? workState_ : itsOwn;
    if (job.loaded) {  // level 0 from the pack
        const Level& l0 = levels[0];
        const Upload u = m_.allocUpload(UINT64(l0.pitch) * UINT64(h), D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
        if (!u.cpu) return nullptr;
        for (int y = 0; y < h; ++y)
            std::memcpy(u.cpu + UINT64(y) * l0.pitch, job.pixels.data() + size_t(y) * size_t(w), size_t(w) * 4);
        m_.transition(image, state, D3D12_RESOURCE_STATE_COPY_DEST);
        m_.list->CopyBufferRegion(image, 0, m_.slots[m_.slot].upload, u.offset, UINT64(l0.pitch) * UINT64(h));
        m_.transition(image, state, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    } else {
        m_.transition(image, state, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        dispatchShuffle(job, image, levels[0]);
    }
    dispatchMips(image, levels);
    if (blocks && compress_ && job.loaded && job.opaque && !dispatchBlocks(image, levels, 0, *blocks)) blocks->clear();
    m_.transition(image, state, D3D12_RESOURCE_STATE_COPY_SOURCE);
    return image;
}

void AiTextures::readBack(const Job& job, ID3D12Resource* image, const Level& top) {
    if (job.loaded || (!writable_ && !job.icon)) return;  // an icon goes to the driver even when no file takes it
    Readback r;  // read once this list has run (finishReadbacks)
    const UINT64 size = UINT64(top.pitch) * UINT64(top.height);
    r.buffer = buffer(m_.device, D3D12_HEAP_TYPE_READBACK, size, D3D12_RESOURCE_STATE_COPY_DEST, false);
    if (!r.buffer) return;
    m_.list->CopyBufferRegion(r.buffer, 0, image, top.at, size);
    r.fence = m_.fenceValue + 1;  // the value the open list's submission signals
    r.name = job.name;
    r.kind = job.kind;
    r.model = job.net >= 0 && size_t(job.net) < nets_.size() ? nets_[size_t(job.net)]->token : std::string();
    r.group = ai::groupName(job.group);
    r.width = top.width;
    r.height = top.height;
    r.pitch = top.pitch;
    r.icon = job.icon;
    r.iconKey = job.iconKey;
    readbacks_.push_back(r);
}

bool AiTextures::finish(Job& job) {
    std::vector<Level> levels, blocks;  // 3.0.28-beta.7: `blocks` - compressed, empty: as it is
    ID3D12Resource* image = makeImage(job, levels, &blocks);
    if (!image) return false;
    const DXGI_FORMAT format = blocks.empty() ? DXGI_FORMAT_B8G8R8A8_UNORM : DXGI_FORMAT_BC7_UNORM;
    // For a result of twice the size the network's first mip level is the texture's top level.
    const size_t skip = !job.loaded && scale_ == 2 ? 1 : 0;
    const Level& top = levels[skip];
    Place place;  // 3.0.27-beta.74 (F176): in the shared heaps, as the game's own
    ID3D12Resource* tex = m_.pictureTexture(
        Renderer::Impl::kRowAi,
        texture2D(top.width, top.height, int(levels.size() - skip), format, D3D12_RESOURCE_FLAG_NONE, 1),
        D3D12_RESOURCE_STATE_COPY_DEST, place);
    if (!tex) return false;
    nameResource(tex, ("AI picture of texture " + std::to_string(job.id)).c_str());  // 2.4.3
    for (size_t i = skip; i < levels.size(); ++i) {
        D3D12_TEXTURE_COPY_LOCATION src{}, dst{};
        src.pResource = image;
        src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src.PlacedFootprint.Offset = levels[i].at;
        src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        src.PlacedFootprint.Footprint.Width = UINT(levels[i].width);
        src.PlacedFootprint.Footprint.Height = UINT(levels[i].height);
        src.PlacedFootprint.Footprint.Depth = 1;
        src.PlacedFootprint.Footprint.RowPitch = levels[i].pitch;
        dst.pResource = tex;
        dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dst.SubresourceIndex = UINT(i - skip);
        if (!blocks.empty()) {  // whole blocks, past the smallest levels' edges too
            const Level& b = blocks[i];
            src.pResource = blocks_;
            src.PlacedFootprint.Offset = b.at;
            src.PlacedFootprint.Footprint.Format = format;
            src.PlacedFootprint.Footprint.Width = UINT(b.width * 4);
            src.PlacedFootprint.Footprint.Height = UINT(b.height * 4);
            src.PlacedFootprint.Footprint.RowPitch = b.pitch;
        }
        m_.list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    }
    readBack(job, image, top);
    // The game may have uploaded other pixels meanwhile, or released the texture: the picture is not its any more.
    const auto it = m_.textures.find(job.id);
    const auto item = items_.find(job.id);
    if (it == m_.textures.end() || item == items_.end() || item->second.state != Item::Waiting ||
        item->second.name != job.name) {
        m_.discard(tex, place);
        return true;
    }
    Texture& t = it->second;
    const UINT srv = m_.allocSrv();
    if (srv == kNoSrv) {
        m_.discard(tex, place);
        return false;
    }
    dropAi(job.id);
    t.ai = tex;
    t.aiRoom = place;
    t.aiState = D3D12_RESOURCE_STATE_COPY_DEST;
    m_.transition(t.ai, t.aiState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    t.aiSrv = srv;
    t.aiWorld = !item->second.ui;
    t.aiUi = item->second.ui;
    t.aiKind = uint8_t(item->second.ui ? ai::Kind::Icons : item->second.kind);  // 2.2.1
    m_.device->CreateShaderResourceView(tex, nullptr, m_.cpuSrvHandle(srv));
    item->second.state = Item::Done;
    item->second.how = uint8_t(job.loaded ? studio::How::Pack : studio::How::Made);  // 2.3
    item->second.bytes = 0;  // 0.44: the copy's video memory
    for (size_t i = skip; i < levels.size(); ++i)
        item->second.bytes += blocks.empty() ? uint64_t(levels[i].width) * uint64_t(levels[i].height) * 4
                                             : uint64_t(blocks[i].width) * uint64_t(blocks[i].height) * 16;
    copiesPacked_ += !blocks.empty();
    aiBytes_ += item->second.bytes;
    item->second.lastUse = frame_;
    keptBytes_ -= item->second.argb.size() * 4;
    item->second.argb.clear();
    item->second.argb.shrink_to_fit();
    ++(job.loaded ? donePack_ : doneNetwork_);
    return true;
}

// The game's sprite cache (0.13): a 256x256 texture whose cells get one frame after another. It is never enlarged as
// a whole - its contents change all the time - but cell by cell into its enlarged copy (Texture::ai), where the game's
// own texture coordinates find the enlarged frame. A new frame goes in plainly enlarged at once, so that a cell
// never shows the frame it held before, and the network's picture replaces it once done, if the cell still holds it.
bool AiTextures::cellOn(uint8_t source) const {
    switch (sprite_exe::Source(source)) {
        case sprite_exe::Source::Monster: return settings_.monsters;
        case sprite_exe::Source::Player: return settings_.players;
        case sprite_exe::Source::Npc: return settings_.npcs;
        case sprite_exe::Source::Item: return settings_.items;
        case sprite_exe::Source::Effect: return settings_.effects;
        case sprite_exe::Source::Interface: return settings_.icons;  // the cursor
        case sprite_exe::Source::Unknown: break;
    }
    return settings_.monsters;  // a file the loader's hook did not see: as most sprites are
}

void AiTextures::noteCells(uint32_t id, Texture& t, const UploadCmd& u, const uint32_t* argb, const SpriteCell* cells,
                           uint32_t count, const uint32_t* pixels) {
    const auto item = items_.find(id);
    if (item != items_.end()) {
        keptBytes_ -= item->second.argb.size() * 4;
        items_.erase(item);
    }
    // The network for sprites (the model for characters): any kind of theirs that is on has made it (0.42: when
    // generating).
    int net = -1;  // 1.6: any group of the frames' - each frame goes to its own group's (cellWritten)
    for (int g = 0; g < ai::kGroups && net < 0; ++g)  // 2.5.28: a group of the sprites' families
        if (ai::familyOf(ai::Group(g)) != ai::Family::World) net = groupNet_[g];
    // 3.0.2-beta.9: while the pack opens, the frames are kept for it (cellWritten)
    if (!packPending_ && !pictures_->anyCells()) return;
    if (!packPending_ && net < 0 && !pack_->isOpen()) return;  // 0.42: nothing to show and none made: as the game
    auto a = atlases_.find(id);
    if (a == atlases_.end()) {
        if (!makeAtlas(id, t)) return;
        a = atlases_.find(id);
    }
    Atlas& at = a->second;
    for (uint32_t i = 0; i < count; ++i) at.grid.noteCell(cells[i].rect);
    // 0.49.3: what changed against what the cache held - the frames the game wrote past its call (or before the cache
    // was seen) are whole cells that changed: looked up as frames too; what the game wrote again unchanged stays.
    std::vector<Rect> changed;
    Rect rest;
    at.grid.update(u.rect, argb, cells, count, changed, rest);
    const auto pixelsOf = [&](const Rect& c) { return argb + size_t(c.top - u.rect.top) * size_t(u.rect.width()) +
                                                      size_t(c.left - u.rect.left); };
    if (!rest.empty()) {  // no cell of the grid: as it is
        // A texel more on each side: the enlargement blends with its neighbours.
        rest = Rect{std::max(rest.left - 1, u.rect.left), std::max(rest.top - 1, u.rect.top),
                    std::min(rest.right + 1, u.rect.right), std::min(rest.bottom + 1, u.rect.bottom)};
        standIn(t, at, rest, pixelsOf(rest), u.rect.width());
    }
    for (const Rect& c : changed) {
        const auto src = at.sources.find(uint32_t(c.top) << 16 | uint32_t(c.left));
        cellWritten(id, t, at, net, c, pixelsOf(c), u.rect.width(), src == at.sources.end() ? 0 : src->second, false);
    }
    for (uint32_t i = 0; i < count; ++i) {
        const Rect c = cells[i].rect;
        if (c.empty() || c.left < u.rect.left || c.top < u.rect.top || c.right > u.rect.right ||
            c.bottom > u.rect.bottom)
            continue;
        at.sources[uint32_t(c.top) << 16 | uint32_t(c.left)] = cells[i].source;
        cellWritten(id, t, at, net, c, pixelsOf(c), u.rect.width(), cells[i].source, true,
                    cells[i].own && pixels ? pixels + (cells[i].own - 1) : nullptr);  // 2.5.23
    }
    plainsMade(t);
}

void AiTextures::cellWritten(uint32_t id, Texture& t, Atlas& a, int net, const Rect& c, const uint32_t* argb,
                             int pitch, uint8_t source, bool seen, const uint32_t* own) {
    const int w = c.width(), h = c.height();
    std::vector<uint32_t> pixels(size_t(w) * size_t(h));
    for (int y = 0; y < h; ++y)
        std::memcpy(pixels.data() + size_t(y) * size_t(w), argb + size_t(y) * size_t(pitch), size_t(w) * 4);
    standIn(t, a, c, pixels.data(), w);  // the frame as the game has it, at once
    // 0.48: every new frame counts - a picture asked for the one before it is not taken any more (until 0.47 only
    // the frames of the kinds on counted: a picture of a monster's frame could go over an NPC's after it).
    const uint32_t frame = ++a.frames[uint32_t(c.top) << 16 | uint32_t(c.left)];
    if (seen)
        ++cellsWritten_;
    else if (!ai::cleared(pixels.data(), w, h, w))
        ++unseen_;
    else
        return;  // a cell the game cleared
    // A frame of no known sprite (written past the game's call): looked up in the pack when any sprite kind is on.
    const bool on = source ? cellOn(source)
                           : settings_.monsters || settings_.players || settings_.npcs || settings_.items;
    if (!on) return;  // a kind that is off: it stays as the game has it
    // 0.22.2: a frame of soft light alone, as the game has it; 0.39.2: or shaped by a soft alpha.
    if (ai::softPicture(pixels.data(), w, h) || ai::softAlpha(pixels.data(), w, h)) {
        ++soft_;
        return;
    }
    Job j;
    j.id = id;
    j.group = ai::groupOfSource(source);  // 1.6: its group's model
    j.net = net >= 0 ? netForPicture(j.group, w, h) : -1;  // 1.6.3: a small frame by the small pictures' model
    j.width = w;
    j.height = h;
    j.cell = true;
    j.cellX = c.left;
    j.cellY = c.top;
    j.border = 1;
    j.alpha = ai::hasTransparency(pixels.data(), w, h);
    j.frame = frame;
    const sprite_exe::Source kind = sprite_exe::Source(source);
    j.kind = kind == sprite_exe::Source::Effect      ? ai::Kind::Effects
             : kind == sprite_exe::Source::Interface ? ai::Kind::Icons
                                                     : ai::Kind::Sprites;
    std::vector<uint32_t> ownPixels;  // 2.5.23: a frame in a dye - its picture in its own colours, coloured as the dye
    if (own) ownPixels.assign(own, own + size_t(w) * size_t(h));
    if (packPending_) {  // 3.0.2-beta.9: looked up once the pack is there, if the game has not written it over
        if (waitingCells_.size() >= 4096) waitingCells_.pop_front();
        waitingCells_.push_back({std::move(j), std::move(pixels), std::move(ownPixels), source, seen});
        return;
    }
    lookUpCell(std::move(j), std::move(pixels), std::move(ownPixels), seen);
}

void AiTextures::lookUpCell(Job j, std::vector<uint32_t> pixels, std::vector<uint32_t> own, bool seen) {
    const int w = j.width, h = j.height;
    const std::string key = ai::keyName(ai::textureKey(pixels.data(), w, h));
    // 0.42: from the texture pack first; 0.48: from the pack alone - generating, the network makes the rest.
    std::string name;  // the frame's picture's name in the pack, found or to be made
    bool found = pictures_->cell(key, name);
    std::string ownKey;
    if (!found && !own.empty()) {  // 2.5.23: by its own colours' picture
        ownKey = ai::keyName(ai::textureKey(own.data(), w, h));
        std::string ownName;
        if (pictures_->cell(ownKey, ownName)) {
            found = true;
            name = ownName;
            j.own = std::move(own);
            j.dyed = pixels;
            ++dyed_;
        }
    }
    if (found) {
        if (!seen) ++unseenFound_;
        note(name, j.kind);
        j.name = name;
        j.pixels = std::move(pixels);
        const uint32_t id = j.id;
        requestPacked(id, name, w, h, std::move(j));
        return;
    }
    if (!seen) return;  // perhaps no frame at all: the network makes none of it
    if (j.net < 0) {  // not generating (1.6: its group's network): the frame stays as the game has it
        ++cellsMissing_;
        return;
    }
    j.name = name;
    j.pixels = std::move(pixels);
    cells_.push_back(std::move(j));
    if (cells_.size() > 4096) cells_.pop_front();  // a crowd: the oldest frames are likely gone anyway
}

bool AiTextures::makeAtlas(uint32_t id, Texture& t) {
    Atlas a;
    a.levels = scale_ == 4 ? 4 : 3;  // down to half the game's texels: sprites are seldom smaller on the screen
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC td{};
    td.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    td.Width = UINT64(t.width) * UINT64(scale_);
    td.Height = UINT(t.height * scale_);
    td.DepthOrArraySize = 1;
    td.MipLevels = UINT16(a.levels);
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    ID3D12Resource* tex = nullptr;
    if (FAILED(m_.device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &td, D3D12_RESOURCE_STATE_COPY_DEST,
                                                  nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&tex))))
        return false;
    nameResource(tex, ("AI sprite cache of texture " + std::to_string(id)).c_str());  // 2.4.3
    const UINT srv = m_.allocSrv();
    if (srv == kNoSrv) {
        m_.discard(tex);
        return false;
    }
    dropAi(id);  // a picture of it as a whole, made before it was seen to be a sprite cache
    t.ai = tex;
    t.aiState = D3D12_RESOURCE_STATE_COPY_DEST;
    t.aiSrv = srv;
    t.aiWorld = true;
    t.aiUi = true;  // the cursor and the interface's other sprites come from the same cache
    t.aiKind = uint8_t(ai::Kind::Sprites);  // 2.2.1
    m_.device->CreateShaderResourceView(tex, nullptr, m_.cpuSrvHandle(srv));
    a.grid.reset(t.width, t.height);
    atlases_[id] = std::move(a);
    return true;
}

void AiTextures::standIn(Texture& t, const Atlas& a, const Rect& r, const uint32_t* argb, int pitch) {
    // The game's own look until the network's picture comes; 3.0.27-beta.78 (F183): written row by row, no level kept.
    if (plainByCard(t, a, r, argb, pitch)) return;
    ai::PlainLevels plain(argb, pitch, r.width(), r.height(), scale_, a.levels);
    for (int i = 0; i < a.levels; ++i) writeLevel(t, i, (r.left * scale_) >> i, (r.top * scale_) >> i, plain);
}

bool AiTextures::plainByCard(Texture& t, const Atlas& a, const Rect& r, const uint32_t* argb, int pitch) {
    const int w = r.width(), h = r.height();
    if (!plain_ || a.levels > 4 || w * h < kPlainLeast) return false;
    const auto planFrom = [&](size_t from) {
        return ai::plainPlan(w, h, scale_, a.levels, from, D3D12_TEXTURE_DATA_PITCH_ALIGNMENT,
                             D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
    };
    PlainCell c;
    c.plan = planFrom(plainsEnd_);
    if (c.plan.end > kWorkMost) {
        plainsMade(t);
        c.plan = planFrom(0);
        if (c.plan.end > kWorkMost) return false;
    }
    const Upload up = m_.allocUpload(UINT64(w) * UINT64(h) * 4, 256);
    if (!up.cpu) return false;
    for (int y = 0; y < h; ++y)
        std::memcpy(up.cpu + size_t(y) * size_t(w) * 4, argb + size_t(y) * size_t(pitch), size_t(w) * 4);
    c.at = r;
    c.texels = up.gpu;
    plainsEnd_ = c.plan.end;
    plains_.push_back(std::move(c));
    return true;
}

void AiTextures::plainsMade(Texture& t) {
    if (plains_.empty()) return;
    std::vector<PlainCell> cells;
    cells.swap(plains_);
    const size_t bytes = plainsEnd_;
    plainsEnd_ = 0;
    if (!t.ai || !ensureWork(bytes)) return;  // no memory: the cells keep what they had until their pictures come
    m_.transition(work_, workState_, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    m_.flushDraws();
    computeBound_ = false;  // the game's draws may have been between
    bindCompute();
    m_.list->SetPipelineState(plain_);
    for (UINT u : {kAiU0, kAiU1, kAiU2})
        m_.list->SetComputeRootUnorderedAccessView(u, work_->GetGPUVirtualAddress());
    for (const PlainCell& c : cells) {
        AiConstants k;
        k.v[0] = uint32_t(c.at.width());
        k.v[1] = uint32_t(c.at.height());
        k.v[2] = uint32_t(scale_);
        k.v[3] = uint32_t(c.plan.levels.size());
        for (size_t l = 0; l < c.plan.levels.size(); ++l) {
            k.v[4 + l] = uint32_t(c.plan.levels[l].at / 4);
            k.v[8 + l] = uint32_t(c.plan.levels[l].pitch / 4);
        }
        k.v[12] = uint32_t(c.plan.levels.back().width);
        k.v[13] = uint32_t(c.plan.levels.back().height);
        m_.list->SetComputeRoot32BitConstants(kAiConstants, 16, k.v, 0);
        m_.list->SetComputeRootShaderResourceView(kAiWeights, c.texels);
        m_.list->Dispatch(k.v[0] / 8 + (k.v[0] % 8 != 0), k.v[1] / 8 + (k.v[1] % 8 != 0), 1);
    }
    m_.transition(work_, workState_, D3D12_RESOURCE_STATE_COPY_SOURCE);
    m_.transition(t.ai, t.aiState, D3D12_RESOURCE_STATE_COPY_DEST);
    for (const PlainCell& c : cells)
        for (size_t l = 0; l < c.plan.levels.size(); ++l) {
            const ai::PlainPlan::Level& v = c.plan.levels[l];
            const int x = (c.at.left * scale_) >> l, y = (c.at.top * scale_) >> l;
            const int dw = std::max(1, (t.width * scale_) >> l), dh = std::max(1, (t.height * scale_) >> l);
            if (x >= dw || y >= dh) continue;
            D3D12_TEXTURE_COPY_LOCATION src{}, dst{};
            src.pResource = work_;
            src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
            src.PlacedFootprint.Offset = v.at;
            src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            src.PlacedFootprint.Footprint.Width = UINT(v.width);
            src.PlacedFootprint.Footprint.Height = UINT(v.height);
            src.PlacedFootprint.Footprint.Depth = 1;
            src.PlacedFootprint.Footprint.RowPitch = UINT(v.pitch);
            dst.pResource = t.ai;
            dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
            dst.SubresourceIndex = UINT(l);
            const D3D12_BOX box{0, 0, 0, UINT(std::min(v.width, dw - x)), UINT(std::min(v.height, dh - y)), 1};
            m_.list->CopyTextureRegion(&dst, UINT(x), UINT(y), 0, &src, &box);
        }
    plainsCard_ += cells.size();
}

void AiTextures::writeLevel(Texture& t, int level, int x, int y, ai::PlainLevels& plain) {
    const int dw = std::max(1, (t.width * scale_) >> level), dh = std::max(1, (t.height * scale_) >> level);
    const int cw = std::min(plain.width(level), dw - x), ch = std::min(plain.height(level), dh - y);
    if (cw <= 0 || ch <= 0) return;
    const UINT pitch = UINT(alignUp64(UINT64(cw) * 4, D3D12_TEXTURE_DATA_PITCH_ALIGNMENT));
    const Upload up = m_.allocUpload(UINT64(pitch) * UINT64(ch), D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
    if (!up.cpu) return;  // no room this frame: the cell keeps what it had until its picture comes
    for (int row = 0; row < ch; ++row)
        std::memcpy(up.cpu + UINT64(row) * pitch, plain.row(level, row), size_t(cw) * 4);
    m_.transition(t.ai, t.aiState, D3D12_RESOURCE_STATE_COPY_DEST);
    D3D12_TEXTURE_COPY_LOCATION src{}, dst{};
    src.pResource = m_.slots[m_.slot].upload;
    src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    src.PlacedFootprint.Offset = up.offset;
    src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    src.PlacedFootprint.Footprint.Width = UINT(cw);
    src.PlacedFootprint.Footprint.Height = UINT(ch);
    src.PlacedFootprint.Footprint.Depth = 1;
    src.PlacedFootprint.Footprint.RowPitch = pitch;
    dst.pResource = t.ai;
    dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    dst.SubresourceIndex = UINT(level);
    m_.list->CopyTextureRegion(&dst, UINT(x), UINT(y), 0, &src, nullptr);
}

bool AiTextures::cellCurrent(const Job& job) const {
    const auto a = atlases_.find(job.id);
    if (a == atlases_.end()) return false;
    const auto f = a->second.frames.find(uint32_t(job.cellY) << 16 | uint32_t(job.cellX));
    const auto t = m_.textures.find(job.id);
    return f != a->second.frames.end() && f->second == job.frame && t != m_.textures.end() && t->second.ai;
}

bool AiTextures::finishIcon(Job& job) {
    std::vector<Level> levels;
    ID3D12Resource* image = makeImage(job, levels);
    if (!image) return false;
    readBack(job, image, levels[!job.loaded && scale_ == 2 ? 1 : 0]);  // to the driver once this list has run
    ++iconsNetwork_;
    return true;
}

void AiTextures::noteIcon(uint64_t key, int width, int height, const uint32_t* argb) {
    const int net = netForPicture(ai::Group::ItemIcons, width, height);  // 2.5.28: item and skill icons
    if (!ready_ || !kindOn_[int(ai::Kind::Icons)] || width <= 0 || height <= 0 || !icons_.insert(key).second) return;
    Job j;
    j.net = net;
    j.width = width;
    j.height = height;
    j.icon = true;
    j.iconKey = key;
    j.kind = ai::Kind::Icons;
    j.group = ai::Group::ItemIcons;
    j.border = 2;
    j.pixels.assign(argb, argb + size_t(width) * size_t(height));
    j.alpha = ai::hasTransparency(j.pixels.data(), width, height);
    if (packPending_) {  // 3.0.2-beta.9: looked up once the pack is there
        waitingIcons_.push_back(std::move(j));
        return;
    }
    lookUpIcon(std::move(j));
}

void AiTextures::lookUpIcon(Job j) {
    const int width = j.width, height = j.height;
    const uint64_t key = j.iconKey;
    std::string name;
    const bool packed = pictures_->icon(ai::keyName(ai::textureKey(j.pixels.data(), width, height)), name);
    j.name = name;
    if (packed) {  // 0.42: the texture pack first; 0.48: alone
        requestPacked(0, name, width, height, std::move(j));
    } else if (j.net >= 0) {  // in turn with the sprite frames - ahead of them (0.22.8): a window shows blocks
        cells_.insert(std::find_if(cells_.begin(), cells_.end(), [](const Job& c) { return !c.icon; }), std::move(j));
    } else {  // 0.47.1: none made and none to make - crisp text makes it by xBR
        ++iconsMissing_;
        if (m_.iconSink) m_.iconSink(m_.iconContext, key, 0, 0, nullptr);
    }
}

bool AiTextures::finishCell(Job& job) {
    std::vector<Level> levels;
    ID3D12Resource* image = makeImage(job, levels);
    if (!image) return false;
    const size_t skip = !job.loaded && scale_ == 2 ? 1 : 0;
    readBack(job, image, levels[skip]);
    if (!cellCurrent(job)) return true;  // the cell has another frame by now: the picture waits in the pack
    Texture& t = m_.textures.find(job.id)->second;
    const Atlas& a = atlases_.find(job.id)->second;
    m_.transition(t.ai, t.aiState, D3D12_RESOURCE_STATE_COPY_DEST);
    for (int i = 0; i < a.levels && skip + size_t(i) < levels.size(); ++i) {
        const Level& l = levels[skip + size_t(i)];
        const int x = (job.cellX * scale_) >> i, y = (job.cellY * scale_) >> i;
        const int dw = std::max(1, (t.width * scale_) >> i), dh = std::max(1, (t.height * scale_) >> i);
        if (x >= dw || y >= dh) break;
        D3D12_TEXTURE_COPY_LOCATION src{}, dst{};
        src.pResource = image;
        src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src.PlacedFootprint.Offset = l.at;
        src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        src.PlacedFootprint.Footprint.Width = UINT(l.width);
        src.PlacedFootprint.Footprint.Height = UINT(l.height);
        src.PlacedFootprint.Footprint.Depth = 1;
        src.PlacedFootprint.Footprint.RowPitch = l.pitch;
        dst.pResource = t.ai;
        dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dst.SubresourceIndex = UINT(i);
        const D3D12_BOX box{0, 0, 0, UINT(std::min(l.width, dw - x)), UINT(std::min(l.height, dh - y)), 1};
        m_.list->CopyTextureRegion(&dst, UINT(x), UINT(y), 0, &src, &box);
    }
    ++(job.loaded ? cellsPack_ : cellsNetwork_);
    return true;
}

void AiTextures::rewritten(uint32_t id, const Texture& t) {  // 3.0.20-beta.20
    if (ready_ && t.ai) dropAi(id);
}

void AiTextures::dropAi(uint32_t id) {
    const auto item = items_.find(id);
    if (item != items_.end() && item->second.bytes) {
        aiBytes_ -= std::min(aiBytes_, item->second.bytes);
        item->second.bytes = 0;
    }
    const auto it = m_.textures.find(id);
    if (it == m_.textures.end() || !it->second.ai) return;
    if (it->second.drawnFor == it->second.ai) m_.dropDrawn(it->second);  // 3.0.29-beta.8
    m_.discard(it->second.ai, it->second.aiRoom);
    it->second.aiRoom = Place{};
    m_.freeSrv.push_back(it->second.aiSrv);
    it->second.ai = nullptr;
    it->second.aiSrv = 0;
}

void AiTextures::drop(Item& item) {
    keptBytes_ -= item.argb.size() * 4;
    item.argb.clear();
    item.argb.shrink_to_fit();
    item.state = Item::Skipped;
}

void AiTextures::noteUpload(uint32_t id, Texture& t, const UploadCmd& u, const uint32_t* argb,
                            const SpriteCell* cells, uint32_t cellCount, const uint32_t* pixels,
                            const std::string* key) {
    if (!ready_ || u.level != 0) return;
    if (cellCount || atlases_.count(id)) {  // a sprite cache: cell by cell
        noteCells(id, t, u, argb, cells, cellCount, pixels);
        return;
    }
    if (t.ai) dropAi(id);  // the game changed a texture the network had done: its own pixels again
    const bool whole = u.rect.left == 0 && u.rect.top == 0 && u.rect.width() == t.width && u.rect.height() == t.height;
    const int most = std::max(maxSide_, kUiPictureMax);  // the world's textures get the setting's at begin()
    if (!whole || t.width < minSide_ || t.height < minSide_ || t.width > most || t.height > most) {
        const auto it = items_.find(id);
        if (it != items_.end()) {
            keptBytes_ -= it->second.argb.size() * 4;
            items_.erase(it);
        }
        return;
    }
    Item& item = items_[id];
    keptBytes_ -= item.argb.size() * 4;
    item.argb.clear();
    item.state = Item::Kept;  // drawn again, it gets its turn again (a result of the old pixels is not taken)
    item.how = uint8_t(studio::How::Missing);
    item.later = item.loading = item.ui = item.waits = false;
    item.name.clear();
    item.mapSerial = 0;
    if (++item.uploads > 3) {  // changed again and again (an effect): not worth the network
        item.state = Item::Skipped;
        item.how = uint8_t(studio::How::Budget);
        return;
    }
    const size_t n = size_t(t.width) * size_t(t.height);
    if (keptBytes_ + n * 4 > kKeptLimit) {
        item.state = Item::Skipped;
        item.how = uint8_t(studio::How::Budget);
        return;
    }
    item.argb.assign(argb, argb + n);
    keptBytes_ += n * 4;
    item.width = t.width;
    item.height = t.height;
    item.key = key ? *key : ai::keyName(ai::textureKey(argb, t.width, t.height));
    // Ahead: a texture of a kind the pack's index knows (or this run saw) goes before it is drawn, after the drawn.
    ai::Kind kind = ai::Kind::None;
    if (pictures_->knownKind(item.key, kind)) begin(id, item, kind, true);
}

void AiTextures::begin(uint32_t id, Item& item, ai::Kind kind, bool later) {
    item.kind = kind;
    if (packPending_) {  // 3.0.2-beta.9: nothing said missing before the pack is there - its pixels kept for it
        item.waits = item.waits || !later;
        return;
    }
    const int k = int(kind);
    if (k >= ai::kKinds || !kindOn_[k]) {  // a lightmap, no world texture, or a kind that is off
        item.how = uint8_t(studio::How::KindOff);
        drop(item);
        return;
    }
    item.ui = kind == ai::Kind::Icons;  // through noteUpload only the interface's big pictures have this kind
    if (!item.ui && (item.width > maxSide_ || item.height > maxSide_)) {  // past the page's "texture sides"
        item.how = uint8_t(studio::How::Size);
        drop(item);
        return;
    }
    if (pictures_->marked(item.key)) {  // 2.3, uaRO Studio: the game's own always - neither the pack's nor made
        item.how = uint8_t(studio::How::Marked);
        drop(item);
        return;
    }
    if (hidden_.count(item.key)) {  // 2.3: its picture off for A/B (Ctrl+Shift+F7)
        item.how = uint8_t(studio::How::Hidden);
        drop(item);
        return;
    }
    // 0.22.2: soft light alone - a torch's glow, a halo, a gradient - stays the game's, also when the pack has a
    // picture of it: the network would turn its gradients into bands. 0.39.2: so does a picture shaped by a soft alpha
    // (smoke, glowing particles): the network's alpha is all or nothing.
    if (item.argb.size() >= size_t(item.width) * size_t(item.height) &&
        (ai::softPicture(item.argb.data(), item.width, item.height) ||
         ai::softAlpha(item.argb.data(), item.width, item.height))) {
        ++soft_;
        item.how = uint8_t(ai::softPicture(item.argb.data(), item.width, item.height) ? studio::How::Soft
                                                                                        : studio::How::Alpha);
        drop(item);
        return;
    }
    item.group = ai::groupOfKind(kind, ai::mapKindOf(map_));  // 1.6: by its group's model; 2.5.28: the map's kind
    item.net = netForPicture(item.group, item.width, item.height);  // -1 when not generating (0.42); 1.6.3: small
    item.state = Item::Waiting;
    pictures_->noteKind(item.key, kind);
    // 0.42: the texture pack first (0.45: at a lower texture detail the whole texture's picture); 0.48: the pack
    // alone - generating, the network makes what it has not.
    std::string name;
    std::vector<uint8_t>().swap(item.shown);
    if (pictures_->texture(item.key, kind, name) ||
        pictures_->alike(item.argb.data(), item.width, item.height, kind, name) ||  // 0.49: a .jpg's, by likeness
        blackKeyed(item, kind, name)) {
        item.name = name;
        item.loading = true;
        item.aheadRead = later;
        item.how = uint8_t(studio::How::Pack);
        note(name, kind);
        requestPacked(id, name, item.width, item.height, Job(), later ? 2 : 1, item.shown);
        return;
    }
    item.name = pack::pictureName(item.ui ? pack::Group::Ui : pack::Group::World, item.key);
    // 2.3: a texture taken anew after uaRO Studio changed the pack has no pixels any more (they went when its picture
    // came): the pack's or the game's, never the network's
    const bool pixels = item.argb.size() >= size_t(item.width) * size_t(item.height) && !item.argb.empty();
    if (item.net < 0 || !pixels) {  // not generating: it stays the game's
        ++missing_[k];
        drop(item);
    } else if (later) {
        item.later = true;
        later_.push_back(id);
    } else {
        queue_.push_back(id);
    }
}

bool AiTextures::blackKeyed(Item& item, ai::Kind kind, std::string& name) {
    std::vector<uint32_t> plain;
    if (item.argb.size() < size_t(item.width) * size_t(item.height) ||
        !ai::plainOfBlackKey(item.argb.data(), item.width, item.height, plain, item.shown))
        return false;
    if (pictures_->texture(ai::keyName(ai::textureKey(plain.data(), item.width, item.height)), kind, name)) {
        ++blackKeyed_;
        return true;
    }
    std::vector<uint8_t>().swap(item.shown);
    return false;
}

void AiTextures::requestPacked(uint32_t id, const std::string& name, int width, int height, Job cell,
                               uint8_t rank, const std::vector<uint8_t>& shown) {
    IoRequest r;
    r.id = id;
    r.name = name;
    r.width = width;
    r.height = height;
    r.shown = shown;
    r.rank = cell.cell || cell.icon ? 0 : rank;  // 0.66: the characters' frames and the icons first
    r.cell = std::move(cell);
    request(std::move(r));
}

bool AiTextures::nextIo(IoRequest& r, bool reads) {
    if (ioIn_.empty()) return false;
    size_t best = ioIn_.size();
    int bestRank = 9;
    for (size_t i = 0; i < ioIn_.size(); ++i) {
        const IoRequest& q = ioIn_[i];
        if (!reads && q.type == IoRequest::Read) continue;  // 3.0.2-beta.10: the pool is full
        const bool first = q.type == IoRequest::Note || q.type == IoRequest::Reload || q.type == IoRequest::Open;
        int rank = first ? -1 : q.type == IoRequest::Write ? 3 : q.rank;
        if (rank == 2 && urgent_.count(q.id)) rank = 1;  // read ahead, in view now
        if (rank < bestRank) {
            bestRank = rank;
            best = i;
            if (rank < 0) break;
        }
    }
    if (best == ioIn_.size()) return false;
    r = std::move(ioIn_[best]);
    ioIn_.erase(ioIn_.begin() + long(best));
    if (r.type == IoRequest::Read) {
        if (bestRank >= 0 && bestRank < r.rank) r.rank = uint8_t(bestRank);  // decoded as one in view too
        urgent_.erase(r.id);
    }
    return true;
}

// 0.48: the pack's index told of the kind and the map a picture was seen as and on - the generating game's alone.
void AiTextures::note(const std::string& name, ai::Kind kind) {
    if (!writable_ || !noted_.insert(name + "\n" + map_).second) return;
    IoRequest r;
    r.type = IoRequest::Note;
    r.name = name;
    r.kind = kind;
    r.map = map_;
    request(std::move(r));
}

void AiTextures::noteWorldUse(uint32_t id, ai::Kind kind) {
    const auto it = items_.find(id);
    if (it == items_.end()) return;
    Item& item = it->second;
    if (kind == ai::Kind::None) return;  // a second stage of a draw that is no ground: says nothing of the texture
    item.lastUse = frame_;
    if (item.kind == ai::Kind::None) item.kind = kind;  // 2.3: for the report, also of a texture it never takes
    noteSeen(item);
    if (item.state == Item::Away) {  // 0.44: its copy was put away - back from the pack
        bringBack(id, item);
        return;
    }
    if (item.state == Item::Kept) {
        if (!item.waits) ++seen_[size_t(kind)];  // 3.0.2-beta.9: once, also while the pack opens
        begin(id, item, kind, false);
    } else if (item.state == Item::Waiting && item.later) {  // done ahead, and in view now: its turn now
        item.later = false;
        if (!item.loading) queue_.push_back(id);
    } else if (item.state == Item::Waiting && item.loading && item.aheadRead) {  // 0.66: its read first now
        item.aheadRead = false;
        EnterCriticalSection(&ioLock_);
        urgent_.insert(id);
        LeaveCriticalSection(&ioLock_);
    }
    // The maps a texture of the kinds on is seen on, once a map each - into the pack's index (0.48).
    if (item.mapSerial != mapSerial_ && (item.state == Item::Waiting || item.state == Item::Done)) {
        item.mapSerial = mapSerial_;
        if (!map_.empty() && !item.name.empty()) note(item.name, item.kind);
    }
}

void AiTextures::noteUiUse(uint32_t id) {
    const auto it = items_.find(id);
    if (it == items_.end()) return;
    Item& item = it->second;
    item.lastUse = frame_;
    noteSeen(item);  // 2.3
    if (item.state == Item::Away) {
        bringBack(id, item);
        return;
    }
    if (item.state != Item::Kept) return;
    if (item.width < kUiPictureSide || item.height < kUiPictureSide) return;  // no big picture: maybe a world one
    if (!item.waits) ++seen_[int(ai::Kind::Icons)];
    begin(id, item, ai::Kind::Icons, false);
}

void AiTextures::setMap(const std::string& map) {
    if (map == map_) return;
    writeSeen();  // 2.3: the map left
    map_ = map;
    ++mapSerial_;
}

void AiTextures::writePick(uint32_t id, int x, int y) {
    const auto it = items_.find(id);
    if (it == items_.end()) {
        LOG_INFO("pick: no AI texture under the cursor at %d, %d", x, y);
        return;
    }
    const Item& item = it->second;
    picked_ = item.key;
    studio::Pick p;
    p.key = item.key;
    p.kind = ai::kindName(item.kind);
    p.how = studio::howName(studio::How(item.how));
    p.map = map_;
    p.picture = item.name;
    p.x = x;
    p.y = y;
    char local[MAX_PATH] = {};
    const DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", local, MAX_PATH);
    if (!n || n >= MAX_PATH) return;
    const std::string folder = std::string(local) + "\\" + studio::kFolder;
    CreateDirectoryA((std::string(local) + "\\uaroGraphics").c_str(), nullptr);
    CreateDirectoryA(folder.c_str(), nullptr);
    CreateDirectoryA((folder + "\\link").c_str(), nullptr);
    win::writeFileAtomic(folder + "\\link\\pick.txt", studio::pickText(p));
    if (HANDLE e = OpenEventA(EVENT_MODIFY_STATE, FALSE, studio::kPickEvent)) {  // the studio running: it opens it
        SetEvent(e);
        CloseHandle(e);
    }
    LOG_INFO("pick: %s (%s, %s) at %d, %d", p.key.c_str(), p.kind.c_str(), p.how.c_str(), x, y);
}

void AiTextures::toggleHidden() {
    if (picked_.empty()) return;
    const bool hide = hidden_.insert(picked_).second;
    if (!hide) hidden_.erase(picked_);
    for (auto& e : items_) {
        Item& item = e.second;
        if (item.key != picked_) continue;
        // 2.4.3: its copy stays in video memory, only not drawn (Texture::aiHidden) - and is drawn again at once.
        // Until now it was freed here and read again from the pack on the way back.
        const auto t = m_.textures.find(e.first);
        if (t != m_.textures.end()) t->second.aiHidden = hide;
        if (hide) {  // the game's texture where its picture was
            if (item.state == Item::Done) item.howShown = item.how;
            if (item.state == Item::Kept || item.state == Item::Away) item.state = Item::Skipped;
            item.how = uint8_t(studio::How::Hidden);
        } else if (item.state == Item::Done) {
            if (item.how == uint8_t(studio::How::Hidden)) item.how = item.howShown;
        } else if (item.state == Item::Skipped) {  // drawn again, its picture is taken again
            item.state = Item::Kept;
            item.how = uint8_t(studio::How::Missing);
        }
    }
    LOG_INFO("A/B: %s %s", picked_.c_str(), hide ? "the game's texture" : "its picture again");
}

void AiTextures::studioChanged() {
    char local[MAX_PATH] = {};
    const DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", local, MAX_PATH);
    std::string text;
    if (n && n < MAX_PATH)
        win::readTextFile(std::string(local) + "\\" + studio::kFolder + "\\link\\changed.txt", text);
    IoRequest r;
    r.type = IoRequest::Reload;
    r.name = text;  // the keys, a line each
    request(std::move(r));
}

void AiTextures::reloaded(IoResult& r) {
    if (!r.ok) return;
    EnterCriticalSection(&ioLock_);
    pack_ = r.reloaded;
    LeaveCriticalSection(&ioLock_);
    auto pictures = std::make_unique<ai::ReadyPictures>(settings_);
    const std::shared_ptr<const pack::Reader> reader = r.reloaded;
    pictures->addPack([reader](const std::string& name) { return reader->has(name); }, r.text);
    pictures_ = std::move(pictures);
    size_t again = 0;
    for (const std::string& key : studio::parseChanged(r.name))
        for (auto& e : items_) {
            Item& item = e.second;
            if (item.key != key) continue;
            dropAi(e.first);  // the game's texture until its picture is read again (or made: generating)
            const auto t = m_.textures.find(e.first);
            if (t != m_.textures.end()) m_.dropMaterial(t->second);  // its material made from the old picture
            item.state = Item::Kept;
            item.how = uint8_t(studio::How::Missing);
            item.later = item.loading = false;
            ++again;
        }
    LOG_INFO("AI textures: the texture pack read again (uaRO Studio): %zu textures take their pictures anew", again);
}

void AiTextures::noteSeen(Item& item) {
    if (seenDir_.empty() || item.counted == frame_ || item.key.empty()) return;
    item.counted = frame_;
    studio::Seen& s = seenOnMap_[item.key];
    s.key = item.key;
    s.kind = uint8_t(item.kind);
    s.how = studio::How(item.how);
    ++s.count;
}

void AiTextures::writeSeen() {
    if (seenDir_.empty() || map_.empty() || seenOnMap_.empty()) {
        seenOnMap_.clear();
        return;
    }
    std::vector<studio::Seen> seen;
    seen.reserve(seenOnMap_.size());
    for (auto& e : seenOnMap_) seen.push_back(std::move(e.second));
    seenOnMap_.clear();
    std::sort(seen.begin(), seen.end(), [](const studio::Seen& a, const studio::Seen& b) { return a.count > b.count; });
    CreateDirectoryA(seenDir_.c_str(), nullptr);
    win::writeFileAtomic(seenDir_ + "\\" + map_ + ".txt", studio::seenText(map_, seen));
    std::vector<std::pair<std::string, int64_t>> files;  // the last 20 maps' reports stay
    WIN32_FIND_DATAA f{};
    HANDLE find = FindFirstFileA((seenDir_ + "\\*.txt").c_str(), &f);
    if (find == INVALID_HANDLE_VALUE) return;
    do {
        const uint64_t t = uint64_t(f.ftLastWriteTime.dwHighDateTime) << 32 | f.ftLastWriteTime.dwLowDateTime;
        files.emplace_back(f.cFileName, int64_t(t / 10000000ull));
    } while (FindNextFileA(find, &f));
    FindClose(find);
    for (const std::string& old : studio::seenToDelete(files)) DeleteFileA((seenDir_ + "\\" + old).c_str());
}

void AiTextures::forget(uint32_t id) {
    const auto it = items_.find(id);
    if (it != items_.end()) {
        aiBytes_ -= std::min(aiBytes_, it->second.bytes);  // its copy goes with the texture (Renderer::retireDying)
        keptBytes_ -= it->second.argb.size() * 4;
        items_.erase(it);
    }
    atlases_.erase(id);  // its enlarged copy goes with the texture (Renderer: Texture::ai)
    if (job_ && job_->id == id) dropJob();  // its buffers serve the next one
}

bool AiTextures::nextJob() {
    if (!loaded_.empty()) {
        job_ = std::make_unique<Job>(std::move(loaded_.front()));
        loaded_.pop_front();
        return true;
    }
    // Sprite frames and the rest of the world take turns: a crowd's stream of new frames does not hold up the ground.
    cellTurn_ = !cellTurn_;
    while (!cells_.empty() && (cellTurn_ || queue_.empty())) {
        Job j = std::move(cells_.front());
        cells_.pop_front();
        if (!j.icon && !cellCurrent(j)) continue;  // the cell has another frame by now
        job_ = std::make_unique<Job>(std::move(j));
        return true;
    }
    for (std::deque<uint32_t>* q : {&queue_, &later_}) {
        while (!q->empty()) {
            const uint32_t id = q->front();
            q->pop_front();
            const auto it = items_.find(id);
            if (it == items_.end()) continue;
            Item& item = it->second;
            if (item.state != Item::Waiting || item.loading || item.argb.empty()) continue;
            if (q == &later_ && !item.later) continue;  // drawn meanwhile: queue_ has it
            item.later = false;
            job_ = std::make_unique<Job>();
            job_->id = id;
            job_->net = item.net;
            job_->name = item.name;
            job_->kind = item.kind;
            job_->group = item.group;
            job_->width = item.width;
            job_->height = item.height;
            job_->pixels = item.argb;
            job_->alpha = ai::hasTransparency(item.argb.data(), item.width, item.height);
            job_->border = item.ui ? 2 : 0;
            return true;
        }
    }
    while (!cells_.empty()) {  // the world's turn, and it had nothing
        Job j = std::move(cells_.front());
        cells_.pop_front();
        if (!j.icon && !cellCurrent(j)) continue;
        job_ = std::make_unique<Job>(std::move(j));
        return true;
    }
    return false;
}

void AiTextures::takeLoaded() {
    std::deque<IoResult> results;
    EnterCriticalSection(&ioLock_);
    results.swap(ioOut_);
    LeaveCriticalSection(&ioLock_);
    const int64_t now = clockNow();
    const double frameMs = lastTake_ ? msBetween(lastTake_, now) : 0.0;  // 3.0.2-beta.12: this frame's length
    lastTake_ = now;
    const auto timed = [&](IoResult& r, int kind) {  // 3.0.2-beta.7: its wait for this frame, then its parts
        r.part[int(ai::LoadPart::Frame)] = msBetween(r.out, now);
        loadTimes_[kind].add(r.part, frameMs);
    };
    for (IoResult& r : results) {
        if (r.opened) {  // 3.0.2-beta.9: the pack opened alongside the game
            packOpened(r);
            if (!ready_) return;  // none after all: off
            continue;
        }
        if (r.reloaded) {  // 2.3: uaRO Studio's change
            reloaded(r);
            continue;
        }
        if (r.cell.icon) {  // an icon: straight back to the driver, or the network after all (0.42: generating)
            Job j = std::move(r.cell);
            if (r.ok && r.width == j.width * scale_ && r.height == j.height * scale_ && m_.iconSink) {
                m_.iconSink(m_.iconContext, j.iconKey, r.width, r.height, r.argb.data());
                ++iconsPack_;
                timed(r, kLoadIcons);
            } else if (j.net >= 0) {
                cells_.push_back(std::move(j));
            } else if (m_.iconSink) {  // 0.47.1: not usable and none to make
                ++iconsMissing_;
                m_.iconSink(m_.iconContext, j.iconKey, 0, 0, nullptr);
            }
            continue;
        }
        if (r.cell.cell) {  // a sprite cache's cell: the picture, or the network after all (0.42: generating)
            Job j = std::move(r.cell);
            if (!cellCurrent(j)) continue;
            if (r.ok && r.width == j.width * scale_ && r.height == j.height * scale_) {
                timed(r, kLoadFrames);  // 0.66; 3.0.2-beta.7: by its parts
                j.loaded = true;
                j.pixels = std::move(r.argb);
                loaded_.push_back(std::move(j));
            } else if (j.net >= 0) {
                cells_.push_back(std::move(j));
            } else {
                ++cellsMissing_;
            }
            continue;
        }
        const auto it = items_.find(r.id);
        if (it == items_.end()) continue;
        Item& item = it->second;
        if (item.state != Item::Waiting || !item.loading || item.name != r.name) continue;
        item.loading = false;
        if (!r.ok || r.width != item.width * scale_ || r.height != item.height * scale_) {
            if (item.net < 0 || item.argb.empty()) {  // 0.42: not generating (0.44: or brought back) - the game's
                drop(item);
                continue;
            }
            // Not usable: the network makes it again, under its own name (not a whole texture's of a lower detail).
            item.name = pack::pictureName(item.ui ? pack::Group::Ui : pack::Group::World, item.key);
            (item.later ? later_ : queue_).push_back(r.id);
            continue;
        }
        timed(r, item.ui ? kLoadUi : kLoadWorld);
        item.later = false;
        Job j;
        j.opaque = r.opaque && !item.ui;  // 3.0.28-beta.7
        j.id = r.id;
        j.net = item.net;
        j.name = item.name;
        j.width = item.width;
        j.height = item.height;
        j.loaded = true;
        j.pixels = std::move(r.argb);
        loaded_.push_back(std::move(j));
    }
}

void AiTextures::finishReadbacks() {
    if (readbacks_.empty()) return;
    const UINT64 done = m_.fence->GetCompletedValue();
    for (size_t i = 0; i < readbacks_.size();) {
        Readback& r = readbacks_[i];
        if (r.fence > done) {
            ++i;
            continue;
        }
        void* mapped = nullptr;
        D3D12_RANGE range{0, SIZE_T(r.pitch) * SIZE_T(r.height)};
        if (SUCCEEDED(r.buffer->Map(0, &range, &mapped))) {
            IoRequest w;  // 0.48: into the texture pack, its kind and the map into its index
            w.type = IoRequest::Write;
            w.name = r.name;
            w.kind = r.kind;
            w.model = r.model;
            w.group = r.group;
            w.map = map_;
            w.width = r.width;
            w.height = r.height;
            w.argb.resize(size_t(r.width) * size_t(r.height));
            for (int y = 0; y < r.height; ++y)
                std::memcpy(w.argb.data() + size_t(y) * size_t(r.width),
                            static_cast<const uint8_t*>(mapped) + size_t(y) * r.pitch, size_t(r.width) * 4);
            D3D12_RANGE none{0, 0};
            r.buffer->Unmap(0, &none);
            if (r.icon && m_.iconSink) m_.iconSink(m_.iconContext, r.iconKey, w.width, w.height, w.argb.data());
            if (writable_ && !w.name.empty()) {
                pictures_->addMade(w.name);  // read from what the I/O thread wrote from now on
                request(std::move(w));
            }
        }
        releaseCom(r.buffer);
        readbacks_.erase(readbacks_.begin() + std::ptrdiff_t(i));
    }
}

void AiTextures::work(bool foreground) {
    if (!ready_ || m_.lost || !m_.open) return;
    background_ = !foreground && generate_;
    computeBound_ = false;
    ++frame_;
    if (changedEvent_ && WaitForSingleObject(changedEvent_, 0) == WAIT_OBJECT_0) studioChanged();  // 2.3
    putAwayOld();
    takeLoaded();
    finishReadbacks();
    double budget = budget_;
    double spent = 0;
    // Finished pictures: their mips and copies are not free either - up to 4M texels a frame (a 512x512 texture
    // enlarged 4 times, or many sprite frames).
    double finishing = 4.0 * 1024 * 1024;
    const auto texels = [this](const Job& j) {
        return double(j.width) * double(j.height) * (j.loaded ? scale_ * scale_ : kNetScale * kNetScale);
    };
    while (budget > 0) {
        if (!job_ && !nextJob()) break;
        Job& j = *job_;
        if (j.loaded) {
            if (finishing <= 0) break;
            finishing -= texels(j);
            if (j.cell) {
                finishCell(j);
            } else if (j.icon) {
                finishIcon(j);
            } else if (!finish(j)) {
                const auto it = items_.find(j.id);
                if (it != items_.end() && it->second.state == Item::Waiting) queue_.push_back(j.id);
            }
            dropJob();
            continue;
        }
        if (nets_[size_t(j.net)]->rrdb && !j.rrdbDone) {  // 1.5: tile by tile, step by step
            bool failed = false;
            const double macs = stepRrdb(j, budget, failed);
            if (failed) {
                LOG_ERROR("AI textures: no GPU memory for a %dx%d texture; it stays as it is", j.width, j.height);
                const auto it = j.cell || j.icon ? items_.end() : items_.find(j.id);
                if (it != items_.end()) drop(it->second);
                dropJob();
                continue;
            }
            budget -= std::max(macs, 1e6);  // an upload or a tile's placing is work too
            spent += macs;
            continue;
        }
        if (!j.rrdbDone && j.conv < 0) {  // an RRDB job here is done: to the finishing below
            if (!ensureBuffers(j.width, j.height) || !uploadInput(j)) {
                LOG_ERROR("AI textures: no GPU memory for a %dx%d texture; it stays as it is", j.width, j.height);
                const auto it = j.cell || j.icon ? items_.end() : items_.find(j.id);
                if (it != items_.end()) drop(it->second);
                dropJob();
                continue;
            }
            j.conv = 0;
            j.row = 0;
        }
        if (size_t(j.conv) < nets_[size_t(j.net)]->model.convs.size()) {
            const double macs = runBand(j, budget);
            budget -= macs;
            spent += macs;
            continue;
        }
        if (j.alpha && j.phase == 0) {  // transparent texels: the alpha's own pass from the next band on
            if (!startAlpha(j)) {
                LOG_ERROR("AI textures: no GPU memory for a %dx%d picture; it stays as it is", j.width, j.height);
                const auto it = j.cell || j.icon ? items_.end() : items_.find(j.id);
                if (it != items_.end()) drop(it->second);
                dropJob();
            }
            continue;
        }
        if (finishing <= 0) break;
        finishing -= texels(j);
        if (j.cell) {
            finishCell(j);
        } else if (j.icon) {
            finishIcon(j);
        } else if (!finish(j)) {
            const auto it = items_.find(j.id);
            if (it != items_.end()) drop(it->second);
        }
        dropJob();
    }
    static_assert(sizeof scheduled_ / sizeof scheduled_[0] == kSlots, "one for each slot");
    scheduled_[m_.slot] = spent;
    logNow(false);
}

void AiTextures::observe(UINT slot, double ms) {
    const double macs = scheduled_[slot];
    scheduled_[slot] = 0;
    if (macs < 1e7 || ms < 0.02) return;  // too little to measure
    // 1.5.4: behind other windows a generating network may take most of the 15 frames' time (66 ms each).
    constexpr double kBackgroundMs = 40.0;
    const double want = macs / ms * (background_ ? std::max(targetMs_, kBackgroundMs) : targetMs_);
    budget_ = std::clamp(budget_ * 0.5 + want * 0.5, 5e7, 5e10);
}

size_t AiTextures::pending() const {
    size_t n = 0;
    for (const auto& [id, item] : items_)
        n += item.state == Item::Waiting && !item.later && (item.loading || !item.argb.empty()) &&
             frame_ - item.lastUse < 30;
    return n;
}

void AiTextures::logNow(bool final) {
    const ULONGLONG now = GetTickCount64();
    if (!final && now - lastLog_ < 30000) return;
    lastLog_ = now;
    if (!doneNetwork_ && !donePack_ && queue_.empty() && later_.empty() && !cellsWritten_ && icons_.empty()) return;
    // What the draws showed: how the kinds come out in the game (the network takes only the ones that are on).
    std::string seen, missing;
    uint32_t anyMissing = cellsMissing_ + iconsMissing_;
    for (int k = 0; k < ai::kKinds; ++k) {
        seen += std::string(k ? ", " : "") + ai::kindName(ai::Kind(k)) + " " + std::to_string(seen_[k]) +
                (!kindOn_[k] ? " (off)" : "");
        missing += std::string(k ? ", " : "") + ai::kindName(ai::Kind(k)) + " " + std::to_string(missing_[k]);
        anyMissing += missing_[k];
    }
    LOG_INFO("AI textures: %u from the pack, %u made by the network, %u written into the pack, %u waiting, %u ahead; "
             "seen %s, lightmaps %u; %u of soft light left as the game's",
             donePack_, doneNetwork_, written_.load(), static_cast<unsigned>(queue_.size() + (job_ ? 1 : 0)),
             static_cast<unsigned>(later_.size()), seen.c_str(), seen_[int(ai::Kind::Lightmap)], soft_);
    // 0.48, in place of the settings app's "Check the keys": what the pack has no picture of.
    if (anyMissing)
        LOG_INFO("AI textures: not in the pack - %s; sprite frames %u, icons %u", missing.c_str(), cellsMissing_,
                 iconsMissing_);
    if (blackKeyed_)  // 2.5.18
        LOG_INFO("AI textures: %u textures of the skills' animations (black their key) by their plain pictures",
                 blackKeyed_);
    if (cellsWritten_)
        LOG_INFO("AI textures: sprite frames - %u written by the game into %u caches, %u from the pack, %u made by the "
                 "network, %u waiting; %zu copies as the game has them made by the card",
                 cellsWritten_, static_cast<unsigned>(atlases_.size()), cellsPack_, cellsNetwork_,
                 static_cast<unsigned>(cells_.size()), plainsCard_);
    std::string times;  // 3.0.2-beta.7: in place of the frames' "read in N ms on average"
    for (int k = 0; k < 4; ++k)
        if (loadTimes_[k].count())
            times += std::string(times.empty() ? "" : "; ") + kLoadKindNames[k] + " " + loadTimes_[k].line();
    if (!times.empty()) LOG_INFO("AI textures: the pack's pictures, ms on average (at most) - %s", times.c_str());
    if (copiesPacked_) LOG_INFO("AI textures: %u of the pictures kept compressed (BC7)", copiesPacked_);
    if (dyed_)  // 2.5.23
        LOG_INFO("AI textures: sprite frames in a dye - %u taken by their pictures in their own colours, coloured as "
                 "the dye",
                 dyed_);
    if (unseen_)  // 0.49.3
        LOG_INFO("AI textures: sprite frames - %u came past the game's call (found changed in their caches), %u of "
                 "them in the pack",
                 unseen_, unseenFound_);
    if (!icons_.empty())
        LOG_INFO("AI textures: icons - %u asked, %u from the pack, %u made by the network, %u of none (xBR's)",
                 static_cast<unsigned>(icons_.size()), iconsPack_, iconsNetwork_, iconsMissing_);
    uint64_t used = 0;
    const uint64_t system = systemMemory(&used);
    size_t copies = 0;
    for (const auto& e : items_) copies += e.second.bytes ? 1 : 0;
    LOG_INFO("AI textures: video memory - the copies %llu MB of their %llu MB (%u textures), %u put away, %u brought "
             "back; the game %llu MB of the %llu MB the system gives it; %s",
             static_cast<unsigned long long>(aiBytes_ >> 20), static_cast<unsigned long long>(vramBudget_ >> 20),
             static_cast<unsigned>(copies), putAway_, broughtBack_, static_cast<unsigned long long>(used >> 20),
             static_cast<unsigned long long>(system >> 20), m_.roomWords().c_str());
}

void AiTextures::request(IoRequest r) {
    r.asked = clockNow();
    EnterCriticalSection(&ioLock_);
    ioIn_.push_back(std::move(r));
    LeaveCriticalSection(&ioLock_);
    SetEvent(ioWake_);
}

DWORD WINAPI AiTextures::ioMain(void* self) {
    static_cast<AiTextures*>(self)->ioLoop();
    return 0;
}

void AiTextures::ioLoop() {
    // 0.48: the pictures made go into the texture pack as they come; its index and central directory after 32 MB of
    // them, 30 seconds and when the game closes - until then they are read from what was written (unsaved_).
    ULONGLONG since = 0;
    size_t unsavedBytes = 0;
    bool failed = false;  // the pack would not take a picture: the rest of this run are not kept either
    for (;;) {
        WaitForSingleObject(ioWake_, since ? 1000 : INFINITE);
        bool stop = false;
        // 0.66: one request at a time, the most urgent first (nextIo) - a map's hundreds of textures known ahead no
        // longer keep the characters' frames waiting behind them.
        for (;;) {
            IoRequest r;
            const bool room = decodeRoom();
            EnterCriticalSection(&ioLock_);
            const bool have = nextIo(r, room);
            stop = ioStop_;
            LeaveCriticalSection(&ioLock_);
            if (!have) break;
            if (r.type == IoRequest::Open) {  // 3.0.2-beta.9: the pack, alongside the game
                IoResult res;
                openPack(res);
                EnterCriticalSection(&ioLock_);
                ioOut_.push_back(std::move(res));
                LeaveCriticalSection(&ioLock_);
                continue;
            }
            if (r.type == IoRequest::Reload) {  // 2.3: uaRO Studio wrote the pack - its directory and index again
                IoResult res;
                res.name = r.name;
                res.reloaded = std::make_shared<pack::Reader>();
                std::string why;
                std::vector<uint8_t> index;
                if (res.reloaded->open(packPath_, why) && res.reloaded->read(pack::kIndexName, index))
                    res.text.assign(index.begin(), index.end());
                res.ok = res.reloaded->isOpen();
                if (!res.ok) LOG_ERROR("AI textures: the texture pack cannot be read again (%s)", why.c_str());
                EnterCriticalSection(&ioLock_);
                ioOut_.push_back(std::move(res));
                LeaveCriticalSection(&ioLock_);
                continue;
            }
            if (r.type == IoRequest::Note) {
                pack::IndexEntry& e = index_.pictures[r.name];
                if (e.kind == ai::Kind::None) e.kind = r.kind;
                if (!r.map.empty() && e.maps.insert(r.map).second) indexChanged_ = true;
                continue;
            }
            if (r.type == IoRequest::Write) {
                std::string error;
                if (failed || (!writer_.isOpen() && !writer_.open(packPath_, true, error))) {
                    if (!failed) LOG_ERROR("AI textures: the pictures made are not kept (%s)", error.c_str());
                    failed = true;
                    continue;
                }
                std::vector<uint8_t> blob;
                win::attempt("texture pack reader",
                             [&] { blob = webp::encode(r.argb.data(), r.width, r.height, kMadeQuality); });
                if (blob.empty() || !writer_.add(r.name, blob.data(), blob.size(), error)) {
                    LOG_ERROR("AI textures: %s not written into the pack (%s); the rest are not kept either",
                              r.name.c_str(), error.empty() ? "WebP" : error.c_str());
                    failed = true;
                    continue;
                }
                pack::IndexEntry& e = index_.pictures[r.name];
                if (e.kind == ai::Kind::None) e.kind = r.kind;
                if (!r.map.empty()) e.maps.insert(r.map);
                e.model = r.model;  // 1.6
                e.group = r.group;
                unsavedBytes += blob.size();
                unsaved_[r.name] = std::move(blob);
                ++written_;
                if (!since) since = GetTickCount64();
                continue;
            }
            DecodeTask task;
            IoResult& res = task.res;
            res.id = r.id;
            res.name = r.name;
            res.cell = std::move(r.cell);
            res.part[int(ai::LoadPart::Queue)] = msBetween(r.asked, clockNow());  // 3.0.2-beta.7
            bool got = false;
            win::attempt("texture pack reader", [&] { got = readBlob(r, res, task.blob); });
            if (!got) {
                res.out = clockNow();
                deliver(std::move(res));
                continue;
            }
            task.width = r.width;
            task.height = r.height;
            task.shown = std::move(r.shown);
            task.pushed = clockNow();
            if (decoders_.empty()) {  // no pool: here, as before 3.0.2-beta.10
                decode(task);
                res.out = clockNow();
                deliver(std::move(res));
                continue;
            }
            EnterCriticalSection(&decodeLock_);
            decodeQueue_.push(r.rank, std::move(task));
            LeaveCriticalSection(&decodeLock_);
            WakeConditionVariable(&decodeReady_);
        }
        const ULONGLONG now = GetTickCount64();
        // At the end the maps seen go into the index too, also when no picture was made.
        const bool due = since && (stop || unsavedBytes >= kBatchBytes || now - since >= 30000);
        if (!failed && (due || (stop && indexChanged_ && (writer_.isOpen() || pack_->isOpen())))) {
            ioCheckpoint();
            since = 0;
            unsavedBytes = 0;
        }
        if (stop) break;
    }
    std::string error;
    if (writer_.isOpen() && !writer_.close(packIndex(), error))
        LOG_ERROR("AI textures: the texture pack not closed (%s)", error.c_str());
}

// The I/O thread's: the index of the pictures the pack holds (a line noted for one never written stays out).
std::string AiTextures::packIndex() const {
    pack::Index out;
    for (const auto& e : index_.pictures)
        if (writer_.has(e.first)) out.pictures.insert(e);
    for (const auto& a : index_.aliases)
        if (writer_.has(a.second)) out.aliases.insert(a);
    for (const auto& n : index_.alike)  // 2.3: a .jpg's likeness was lost so
        if (writer_.has(n.first)) out.alike.insert(n);
    for (const auto& m : index_.made)  // 2.3: uaRO Studio's lines stay
        if (writer_.has(m.first)) out.made.insert(m);
    out.ownAlways = index_.ownAlways;
    out.materials = index_.materials;
    return pack::indexText(out);
}

// The I/O thread's: a picture of the pack - written this run and not yet in its directory, in the pack as the game
// found it, or in it since a checkpoint - 4 times the game's texture: twice at x2, and (0.45) a whole texture's
// picture for one at a lower texture detail, 8 or 16 times its size.
bool AiTextures::readBlob(const IoRequest& r, IoResult& res, std::vector<uint8_t>& blob) {
    const int64_t from = clockNow();  // 3.0.2-beta.7
    EnterCriticalSection(&ioLock_);
    const std::shared_ptr<pack::Reader> reader = pack_;  // 2.3: swapped by a reload of the studio's
    LeaveCriticalSection(&ioLock_);
    const auto u = unsaved_.find(r.name);
    if (u != unsaved_.end())
        blob = u->second;
    else if (!reader->read(r.name, blob) && !(fresh_.isOpen() && fresh_.read(r.name, blob)))
        return false;
    res.part[int(ai::LoadPart::Read)] = msBetween(from, clockNow());
    return true;
}

void AiTextures::deliver(IoResult&& res) {
    EnterCriticalSection(&ioLock_);
    ioOut_.push_back(std::move(res));
    LeaveCriticalSection(&ioLock_);
}

// 3.0.2-beta.10, a pool's worker (or the I/O thread without one): the picture decoded - 4 times the game's texture:
// twice at x2, and (0.45) a whole texture's picture for one at a lower texture detail, 8 or 16 times its size.
void AiTextures::decode(DecodeTask& t) {
    if (win::attempt("texture decoder", [&] { unpack(t); })) return;
    t.res.ok = false;
    std::vector<uint32_t>().swap(t.res.argb);
}

void AiTextures::unpack(DecodeTask& t) {
    IoResult& res = t.res;
    const int64_t from = clockNow();
    res.ok = webp::decode(t.blob.data(), t.blob.size(), res.argb, res.width, res.height);
    std::vector<uint8_t>().swap(t.blob);
    if (!res.ok) return;
    const int64_t decoded = clockNow();
    res.part[int(ai::LoadPart::Decode)] = msBetween(from, decoded);
    while (t.width > 0 && t.height > 0 && res.width > t.width * scale_ && res.height > t.height * scale_ &&
           res.width % 2 == 0 && res.height % 2 == 0)
        ai::halve(res.argb, res.width, res.height);
    if (!t.shown.empty())  // 2.5.18: the plain texture's picture for one keyed black - the key on it
        ai::keyAway(res.argb, res.width, res.height, t.shown, t.width, t.height);
    const Job& cj = res.cell;  // 2.5.23: a frame in a dye from its picture in its own colours
    if (!cj.own.empty() && res.width == cj.width * scale_ && res.height == cj.height * scale_)
        ai::recolour(res.argb, res.width, res.height, cj.own.data(), cj.dyed.data(), cj.width, cj.height);
    if (compress_ && !cj.cell && !cj.icon)  // 3.0.28-beta.7
        res.opaque = ai::whole(res.argb.data(), size_t(res.width) * size_t(res.height));
    res.part[int(ai::LoadPart::Fit)] = msBetween(decoded, clockNow());
}

DWORD WINAPI AiTextures::decodeMain(void* self) {
    static_cast<AiTextures*>(self)->decodeLoop();
    return 0;
}

void AiTextures::decodeLoop() {
    for (;;) {
        DecodeTask task;
        EnterCriticalSection(&decodeLock_);
        while ((decodeQueue_.empty() || decoding_ >= decodeMost_) && !decodeStop_)
            SleepConditionVariableCS(&decodeReady_, &decodeLock_, INFINITE);
        const bool have = !decodeStop_ && decodeQueue_.pop(task);
        decoding_ += have;
        LeaveCriticalSection(&decodeLock_);
        if (!have) return;  // stopping
        task.res.part[int(ai::LoadPart::Queue)] += msBetween(task.pushed, clockNow());  // waited for a worker too
        decode(task);
        task.res.out = clockNow();
        deliver(std::move(task.res));
        EnterCriticalSection(&decodeLock_);
        --decoding_;
        LeaveCriticalSection(&decodeLock_);
        SetEvent(ioWake_);  // room for the I/O thread's next read
    }
}

void AiTextures::mapShown(bool shown) {
    if (shown == mapShown_ || !decodeLockMade_ || decoders_.empty()) return;
    mapShown_ = shown;
    EnterCriticalSection(&decodeLock_);
    decodeMost_ = ai::unpackedAtOnce(int(decoders_.size()), shown);
    LeaveCriticalSection(&decodeLock_);
    WakeAllConditionVariable(&decodeReady_);
}

// The I/O thread's: whether the pool takes another picture (twice its workers waiting at most)
bool AiTextures::decodeRoom() {
    if (decoders_.empty()) return true;
    EnterCriticalSection(&decodeLock_);
    const bool room = decodeQueue_.size() < decoders_.size() * 2;
    LeaveCriticalSection(&decodeLock_);
    return room;
}

// The I/O thread's: the index of what the pack holds and its central directory after the last picture - a whole ZIP
// again - and the pack read anew for what this run wrote.
bool AiTextures::ioCheckpoint() {
    std::string error;
    if (!writer_.isOpen() && !writer_.open(packPath_, true, error)) {
        LOG_ERROR("AI textures: the texture pack's index not written (%s)", error.c_str());
        return false;
    }
    if (!writer_.checkpoint(packIndex(), error)) {
        LOG_ERROR("AI textures: the texture pack's index not written (%s)", error.c_str());
        return false;
    }
    std::string why;
    fresh_.close();
    if (!fresh_.open(packPath_, why)) LOG_ERROR("AI textures: the texture pack cannot be read again (%s)", why.c_str());
    unsaved_.clear();
    indexChanged_ = false;
    return true;
}

bool AiTextures::ensureScratch(UINT64 words) {
    const UINT64 bytes = words * 4;
    if (bytes <= scratchBytes_ && scratch_) return true;
    if (scratch_) m_.discard(scratch_);  // freed once this list has run
    scratch_ = buffer(m_.device, D3D12_HEAP_TYPE_DEFAULT, bytes, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, true);
    scratchBytes_ = scratch_ ? bytes : 0;
    scratchState_ = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
    return scratch_ != nullptr;
}

double AiTextures::stepRrdb(Job& job, double budget, bool& failed) {
    const Net& net = *nets_[size_t(job.net)];
    const ai::RrdbModel& rm = net.rrdbModel;
    if (job.tiles.empty()) {  // the start: the picture's planes, its tiles and its image
        job.tiles = ai::rrdbTiles(job.width, job.height);
        ai::prepareInput(job.pixels.data(), job.width, job.height, job.source);
        UINT64 bytes = 0;
        layout(job.width * kNetScale, job.height * kNetScale, job.levels, bytes);
        job.image = buffer(m_.device, D3D12_HEAP_TYPE_DEFAULT, bytes, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, true);
        if (!job.image) {
            failed = true;
            return 0;
        }
        job.tile = 0;
        job.phase = 0;
        job.conv = -1;
        return 0;
    }
    const ai::Tile& t = job.tiles[job.tile];
    // Past the picture's edge as the job says when the tile is all of it; else the margins hold it, zeros past them.
    const bool whole = job.tiles.size() == 1;
    const ai::Border edge = job.border == 1 ? ai::Border::Zero : job.border == 2 ? ai::Border::Clamp : ai::Border::Wrap;
    const ai::RrdbLayout lay = ai::rrdbLayout(rm, t.inWidth, t.inHeight);
    if (job.conv < 0) {  // the tile's input: the colour, or (phase 1) the alpha as a grey picture
        if (!ensureScratch(lay.words)) {
            failed = true;
            return 0;
        }
        std::vector<float> in;
        const size_t n = size_t(job.width) * size_t(job.height);
        ai::tileInput(job.source.data() + (job.phase ? 3 * n : 0), job.phase ? 1 : 3, job.width, job.height, t,
                      edge, in);
        if (job.phase) {
            const size_t m = in.size();
            in.resize(3 * m);
            std::copy(in.begin(), in.begin() + long(m), in.begin() + long(m));
            std::copy(in.begin(), in.begin() + long(m), in.begin() + long(2 * m));
        }
        const UINT64 bytes = UINT64(in.size()) * 4;
        const Upload u = m_.allocUpload(bytes, 256);
        if (!u.cpu) {
            failed = true;
            return 0;
        }
        std::memcpy(u.cpu, in.data(), bytes);
        m_.transition(scratch_, scratchState_, D3D12_RESOURCE_STATE_COPY_DEST);
        m_.list->CopyBufferRegion(scratch_, UINT64(lay.at[int(ai::Buf::Img)]) * 4, m_.slots[m_.slot].upload, u.offset,
                                  bytes);
        m_.transition(scratch_, scratchState_, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        job.conv = 0;
        job.row = 0;
        return 0;
    }
    if (size_t(job.conv) < net.program.size()) {  // a band of rows of the next step
        const ai::Op& o = net.program[size_t(job.conv)];
        const ai::Model::Conv& c = net.model.convs[size_t(o.conv)];
        const int w = t.inWidth * o.scale, h = t.inHeight * o.scale;
        const double perRow = double(w) * c.out * c.in * 9;
        const double fits = budget / perRow;
        const int rows = fits >= double(h) ? h : std::max(8, int(fits) / 8 * 8);
        const int end = std::min(job.row + rows, h);
        AiConstants k;
        ai::convConstants(rm, o, t, lay, whole ? job.border : 1u, job.row, end, k.v);
        dispatchRrdbConv(net, k.v);
        const double macs = perRow * (end - job.row);
        job.row = end;
        if (job.row >= h) {
            ++job.conv;
            job.row = 0;
        }
        return macs;
    }
    // The tile's middle into the image; the next tile, the alpha's pass, or done.
    AiConstants k;
    ai::placeConstants(t, lay, job.levels[0].pitch / 4, uint32_t(job.levels[0].at / 4), job.phase, k.v);
    bindCompute();
    m_.list->SetPipelineState(place_);
    m_.list->SetComputeRoot32BitConstants(kAiConstants, 16, k.v, 0);
    m_.list->SetComputeRootUnorderedAccessView(kAiU0, scratch_->GetGPUVirtualAddress());
    m_.list->SetComputeRootUnorderedAccessView(kAiU1, job.image->GetGPUVirtualAddress());
    m_.list->SetComputeRootUnorderedAccessView(kAiU2, scratch_->GetGPUVirtualAddress());
    m_.list->Dispatch(UINT((t.width * kNetScale + 7) / 8), UINT((t.height * kNetScale + 7) / 8), 1);
    uavBarrier();
    job.conv = -1;
    if (++job.tile < job.tiles.size()) return 0;
    if (job.alpha && job.phase == 0) {
        job.phase = 1;
        job.tile = 0;
    } else {
        job.rrdbDone = true;
        job.source.clear();
        job.source.shrink_to_fit();
    }
    return 0;
}

void AiTextures::dispatchRrdbConv(const Net& net, const uint32_t k[16]) {
    bindCompute();
    m_.list->SetComputeRootShaderResourceView(kAiWeights, net.weights->GetGPUVirtualAddress());
    m_.list->SetPipelineState(conv_);
    m_.list->SetComputeRoot32BitConstants(kAiConstants, 16, k, 0);
    m_.list->SetComputeRootUnorderedAccessView(kAiU0, scratch_->GetGPUVirtualAddress());
    m_.list->SetComputeRootUnorderedAccessView(kAiU1, scratch_->GetGPUVirtualAddress());
    m_.list->SetComputeRootUnorderedAccessView(kAiU2, scratch_->GetGPUVirtualAddress());
    m_.list->Dispatch(UINT((k[0] + 7) / 8), UINT((k[8] - k[7] + 7) / 8), UINT((k[3] + 15) / 16));
    uavBarrier();
}

bool AiTextures::traceRrdb(int net, const std::vector<uint32_t>& argb, int width, int height, std::string& error) {
    const Net& n = *nets_[size_t(net)];
    const ai::RrdbModel& rm = n.rrdbModel;
    ai::Tile t;
    t.width = t.inWidth = width;
    t.height = t.inHeight = height;
    const ai::RrdbLayout lay = ai::rrdbLayout(rm, width, height);
    std::vector<float> planes;
    ai::prepareInput(argb.data(), width, height, planes);
    std::vector<float> u(lay.words, 0.0f);
    const size_t inWords = size_t(3) * size_t(width) * size_t(height);
    std::copy(planes.begin(), planes.begin() + long(inWords), u.begin() + long(lay.at[int(ai::Buf::Img)]));
    if (!m_.begin() || !ensureScratch(lay.words)) {
        error = "no GPU memory for the self-test";
        return false;
    }
    computeBound_ = false;
    ID3D12Resource* back =
        buffer(m_.device, D3D12_HEAP_TYPE_READBACK, lay.words * 4, D3D12_RESOURCE_STATE_COPY_DEST, false);
    const Upload up = m_.allocUpload(UINT64(inWords) * 4, 256);
    if (!back || !up.cpu) {
        m_.submit();
        releaseCom(back);
        error = "no GPU memory for the self-test";
        return false;
    }
    std::memcpy(up.cpu, u.data() + lay.at[int(ai::Buf::Img)], inWords * 4);
    m_.transition(scratch_, scratchState_, D3D12_RESOURCE_STATE_COPY_DEST);
    m_.list->CopyBufferRegion(scratch_, UINT64(lay.at[int(ai::Buf::Img)]) * 4, m_.slots[m_.slot].upload, up.offset,
                              UINT64(inWords) * 4);
    m_.transition(scratch_, scratchState_, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    for (size_t i = 0; i < n.program.size(); ++i) {
        const ai::Op& o = n.program[i];
        const ai::Model::Conv& c = n.model.convs[size_t(o.conv)];
        uint32_t k[16];
        ai::convConstants(rm, o, t, lay, 0, 0, height * o.scale, k);
        dispatchRrdbConv(n, k);
        ai::convReference(k, rm.net.data.data(), u);
        // The step's output read back: as many planes as it writes, from where it writes them.
        const UINT64 count = UINT64(c.out) * UINT64(k[0]) * UINT64(k[1]);
        m_.transition(scratch_, scratchState_, D3D12_RESOURCE_STATE_COPY_SOURCE);
        m_.list->CopyBufferRegion(back, 0, scratch_, UINT64(k[13]) * 4, count * 4);
        m_.transition(scratch_, scratchState_, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        m_.waitIdle();
        computeBound_ = false;
        const HRESULT removed = m_.device->GetDeviceRemovedReason();
        void* mapped = nullptr;
        if (m_.lost || FAILED(removed) || FAILED(back->Map(0, nullptr, &mapped))) {
            char text[160];
            std::snprintf(text, sizeof text, "the graphics card stopped at step %u of %u (conv %d): 0x%08lx",
                          unsigned(i), unsigned(n.program.size()), o.conv, static_cast<unsigned long>(removed));
            error = text;
            releaseCom(back);
            return false;
        }
        const float* got = static_cast<const float*>(mapped);
        size_t worstAt = 0;
        double worst = 0;
        for (UINT64 j = 0; j < count; ++j) {
            const double want = u[size_t(k[13] + j)];
            const double d = std::fabs(double(got[j]) - want) / (1.0 + std::fabs(want));
            if (!(d <= worst)) {  // NaN too
                worst = std::isnan(d) ? 1e30 : d;
                worstAt = size_t(j);
            }
        }
        const float sawGpu = got[worstAt];
        back->Unmap(0, nullptr);
        if (worst > 1e-3) {
            char text[260];
            std::snprintf(text, sizeof text, "step %u of %u (conv %d, %dx%d, in %d out %d, flags %u) differs: GPU %g, "
                          "CPU %g at word %u",
                          unsigned(i), unsigned(n.program.size()), o.conv, int(k[0]), int(k[1]), c.in, c.out, k[9],
                          double(sawGpu), double(u[k[13] + worstAt]), unsigned(worstAt));
            error = text;
            releaseCom(back);
            return false;
        }
        if (!m_.begin()) {
            releaseCom(back);
            error = "no GPU for the self-test";
            return false;
        }
    }
    m_.submit();
    releaseCom(back);
    return true;
}

bool AiTextures::selfTestRrdb(int net, std::string& error) {
    // As selfTest: a 16x16 texture with a transparent band through the GPU's steps and the CPU's (core/ai/rrdb), each
    // way past the edge, the alpha's pass with the interface's.
    const ai::RrdbModel& rm = nets_[size_t(net)]->rrdbModel;
    const int w = 16, h = 16, ow = w * kNetScale, oh = h * kNetScale;
    std::vector<uint32_t> argb(size_t(w * h));
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const uint32_t r = uint32_t(x * 15), g = uint32_t(y * 15), b = uint32_t((x * 7 + y * 11) % 256);
            const uint32_t a = (x + y > 12 && x + y < 17) ? 0u : 255u;
            argb[size_t(y * w + x)] = a << 24 | r << 16 | g << 8 | b;
        }
    std::vector<float> planes;
    ai::prepareInput(argb.data(), w, h, planes);
    const size_t n = size_t(w) * size_t(h), plane = size_t(ow) * size_t(oh);
    const ai::Border borders[3] = {ai::Border::Wrap, ai::Border::Zero, ai::Border::Clamp};  // as Job::border
    for (uint32_t mode = 0; mode < 3; ++mode) {
        std::vector<float> out(3 * plane), alphaOut;
        ai::runRrdb(rm, planes.data(), w, h, out.data(), borders[mode]);
        if (mode == 2) {
            std::vector<float> grey(3 * n);
            for (size_t c = 0; c < 3; ++c) std::copy(planes.begin() + long(3 * n), planes.begin() + long(4 * n),
                                                    grey.begin() + long(c * n));
            alphaOut.resize(3 * plane);
            ai::runRrdb(rm, grey.data(), w, h, alphaOut.data(), ai::Border::Clamp);
        }
        Job j;
        j.net = net;
        j.width = w;
        j.height = h;
        j.pixels = argb;
        j.border = mode;
        j.alpha = mode == 2;
        if (!m_.begin()) {
            error = "no GPU for the self-test";
            return false;
        }
        computeBound_ = false;
        bool failed = false;
        while (!j.rrdbDone && !failed) stepRrdb(j, 1e18, failed);
        ID3D12Resource* back = failed ? nullptr
                                      : buffer(m_.device, D3D12_HEAP_TYPE_READBACK,
                                               UINT64(j.levels[0].pitch) * UINT64(oh), D3D12_RESOURCE_STATE_COPY_DEST,
                                               false);
        if (failed || !back) {
            m_.submit();
            releaseCom(j.image);
            error = "no GPU memory for the self-test";
            return false;
        }
        D3D12_RESOURCE_STATES imageState = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        m_.transition(j.image, imageState, D3D12_RESOURCE_STATE_COPY_SOURCE);
        m_.list->CopyBufferRegion(back, 0, j.image, 0, UINT64(j.levels[0].pitch) * UINT64(oh));
        m_.waitIdle();
        computeBound_ = false;
        int worst = 0, alphaDiffers = 0;
        void* mapped = nullptr;
        const bool ok = !m_.lost && SUCCEEDED(back->Map(0, nullptr, &mapped));
        if (ok) {
            for (int y = 0; y < oh; ++y)
                for (int x = 0; x < ow; ++x) {
                    const uint32_t g =
                        static_cast<const uint32_t*>(mapped)[size_t(y) * (j.levels[0].pitch / 4) + size_t(x)];
                    const size_t i = size_t(y) * size_t(ow) + size_t(x);
                    for (int c = 0; c < 3; ++c) {
                        const int want = int(out[size_t(c) * plane + i] * 255.0f + 0.5f);
                        worst = std::max(worst, std::abs(want - int((g >> (16 - 8 * c)) & 255)));
                    }
                    if (mode == 2) {
                        const float v = alphaOut[i] + alphaOut[plane + i] + alphaOut[2 * plane + i];
                        if (((g >> 24) != 0) != (v >= 1.5f)) ++alphaDiffers;
                    }
                }
            back->Unmap(0, nullptr);
        }
        releaseCom(back);
        releaseCom(j.image);
        if (!ok || worst > 2 || alphaDiffers > ow * oh / 50) {
            char text[220];
            std::snprintf(text, sizeof text, "%s: the GPU's network does not match the CPU's (border %u: largest "
                          "difference %d of 255, %d transparency differences)", nets_[size_t(net)]->name.c_str(),
                          mode, worst, alphaDiffers);
            error = ok ? text : "the self-test could not be read";
            // 1.5.3: then step by step (some seconds) - which step the card goes its own way at, for the log.
            std::string step;
            if (ok && !traceRrdb(net, argb, w, h, step)) error += "; " + step;
            return false;
        }
    }
    return true;
}

bool AiTextures::selfTest(int net, std::string& error) {
    if (nets_[size_t(net)]->rrdb) return selfTestRrdb(net, error);  // 1.5
    // A 16x16 texture with a transparent band through the network on the GPU, and the same on the CPU (core/ai): the
    // colour with each way past the edge (a world texture's, a sprite cell's, an interface picture's) and the alpha's
    // own pass - every channel within 2 of 255 and nearly the same transparency, or the feature stays off.
    const ai::Model& model = nets_[size_t(net)]->model;
    const int w = 16, h = 16, ow = w * kNetScale, oh = h * kNetScale;
    std::vector<uint32_t> argb(size_t(w * h));
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const uint32_t r = uint32_t(x * 15), g = uint32_t(y * 15), b = uint32_t((x * 7 + y * 11) % 256);
            const uint32_t a = (x + y > 12 && x + y < 17) ? 0u : 255u;
            argb[size_t(y * w + x)] = a << 24 | r << 16 | g << 8 | b;
        }
    std::vector<float> planes;
    ai::prepareInput(argb.data(), w, h, planes);
    std::vector<Level> levels;
    UINT64 bytes = 0;
    layout(ow, oh, levels, bytes);
    const ai::Border borders[3] = {ai::Border::Wrap, ai::Border::Zero, ai::Border::Clamp};  // as Job::border
    for (uint32_t mode = 0; mode < 3; ++mode) {
        std::vector<float> out(size_t(3 * ow * oh));
        ai::upscale(model, planes.data(), w, h, out.data(), borders[mode]);
        std::vector<uint8_t> alpha;
        if (mode == 2) ai::upscaleAlpha(model, planes.data() + 3 * w * h, w, h, alpha, ai::Border::Clamp);
        Job j;
        j.net = net;
        j.width = w;
        j.height = h;
        j.pixels = argb;
        j.border = mode;
        if (!ensureBuffers(w, h) || !m_.begin() || !uploadInput(j)) {
            error = "no GPU memory for the self-test";
            return false;
        }
        computeBound_ = false;
        for (j.conv = 0; size_t(j.conv) < model.convs.size();) runBand(j, 1e18);
        ID3D12Resource* image =
            buffer(m_.device, D3D12_HEAP_TYPE_DEFAULT, bytes, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, true);
        ID3D12Resource* back = buffer(m_.device, D3D12_HEAP_TYPE_READBACK, UINT64(levels[0].pitch) * UINT64(oh),
                                      D3D12_RESOURCE_STATE_COPY_DEST, false);
        if (image && back) dispatchShuffle(j, image, levels[0]);
        if (!image || !back || (mode == 2 && !uploadAlphaInput(j))) {
            releaseCom(image);
            releaseCom(back);
            m_.submit();
            error = "no GPU memory for the self-test";
            return false;
        }
        if (mode == 2) {  // the alpha's own pass, as an interface picture's
            for (j.conv = 0; size_t(j.conv) < model.convs.size();) runBand(j, 1e18);
            dispatchAlpha(j, image, levels[0]);
        }
        D3D12_RESOURCE_STATES imageState = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        m_.transition(image, imageState, D3D12_RESOURCE_STATE_COPY_SOURCE);
        m_.list->CopyBufferRegion(back, 0, image, 0, UINT64(levels[0].pitch) * UINT64(oh));
        m_.waitIdle();
        computeBound_ = false;
        int worst = 0, alphaDiffers = 0;
        void* mapped = nullptr;
        const bool ok = !m_.lost && SUCCEEDED(back->Map(0, nullptr, &mapped));
        if (ok) {
            const size_t plane = size_t(ow) * size_t(oh);
            for (int y = 0; y < oh; ++y)
                for (int x = 0; x < ow; ++x) {
                    const uint32_t g =
                        static_cast<const uint32_t*>(mapped)[size_t(y) * (levels[0].pitch / 4) + size_t(x)];
                    const size_t i = size_t(y) * size_t(ow) + size_t(x);
                    for (int c = 0; c < 3; ++c) {
                        const int want = int(out[size_t(c) * plane + i] * 255.0f + 0.5f);
                        const int got = int((g >> (16 - 8 * c)) & 255);
                        worst = std::max(worst, std::abs(want - got));
                    }
                    if (mode == 2 && ((g >> 24) != 0) != (alpha[i] != 0)) ++alphaDiffers;
                }
            back->Unmap(0, nullptr);
        }
        releaseCom(image);
        releaseCom(back);
        if (!ok || worst > 2 || alphaDiffers > ow * oh / 50) {
            char text[220];
            std::snprintf(text, sizeof text, "%s: the GPU's network does not match the CPU's (border %u: largest "
                          "difference %d of 255, %d transparency differences)", nets_[size_t(net)]->name.c_str(),
                          mode, worst, alphaDiffers);
            error = ok ? text : "the self-test could not be read";
            return false;
        }
    }
    return true;
}

}  // namespace uagfx::gpu
