#include "win/gpu/map_files.hpp"

#include "core/grf/grf.hpp"
#include "core/text.hpp"
#include "core/zip.hpp"
#include "win/game_files.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {
namespace {

bool endsWith(const std::string& s, const char* ext) { return s.size() > 4 && s.compare(s.size() - 4, 4, ext) == 0; }

// what of a zip is indexed: the maps, 2.0: the models, for the trees, 2.6.18: a map's ground, 3.0.4-beta.10: its
// pictures
bool wanted(const std::string& n) {
    return endsWith(n, ".rsw") || endsWith(n, ".rsm") || endsWith(n, ".gnd") ||
           (n.compare(0, 13, "data\\texture\\") == 0 && endsWith(n, ".bmp"));
}

}  // namespace

struct MapFiles::Archive {
    std::string path;
    bool grf = false;
    bool tried = false;
    bool ok = false;
    zip::Index zip;
    grf::Archive g;
};

MapFiles::MapFiles() = default;
MapFiles::~MapFiles() = default;

void MapFiles::of(const std::string& dir) {
    if (dir_ == dir) return;
    dir_ = dir;
    archives_.clear();
    for (const std::string& file : win::gamefiles::archives(dir)) {
        auto a = std::make_unique<Archive>();
        a->path = file.find(':') != std::string::npos ? file : dir + "\\" + file;
        const std::string ext = text::lower(file.size() > 4 ? file.substr(file.size() - 4) : "");
        if (ext != ".grf" && ext != ".zip" && ext != ".gpf") continue;
        a->grf = ext != ".zip";
        archives_.push_back(std::move(a));
    }
}

bool MapFiles::open(Archive& a) {
    if (a.tried) return a.ok;
    a.tried = true;
    std::string why;
    a.ok = a.grf ? a.g.openToRead(a.path, why) : a.zip.open(a.path, wanted, why);  // 2.3.1: reading alone
    if (!a.ok) LOG_INFO("map objects: %s cannot be read (%s)", a.path.c_str(), why.c_str());
    return a.ok;
}

void MapFiles::readWhole(const std::string& given, std::vector<uint8_t>& out, std::string& from) {
    from.clear();
    const std::string entry = win::gamefiles::Reader::realName(dir_, given);
    if (win::gamefiles::readWhole(dir_ + "\\" + entry, out)) {
        from = "the data folder";
        return;
    }
    std::string why;
    win::Locked l(lock_.its);
    for (const std::unique_ptr<Archive>& at : archives_) {
        Archive& a = *at;
        if (!open(a)) continue;
        if (a.grf ? a.g.find(entry) && a.g.read(entry, out, why) : a.zip.has(entry) && a.zip.read(entry, out, why)) {
            from = a.path.substr(a.path.find_last_of('\\') + 1);
            return;
        }
    }
}

bool MapFiles::read(const std::string& given, std::vector<uint8_t>& out) {
    const std::string entry = win::gamefiles::Reader::realName(dir_, given);
    const std::string low = text::lower(entry);
    if (win::gamefiles::readWhole(dir_ + "\\" + entry, out)) return true;
    std::string why;
    for (size_t i = 0; i < archives_.size() * 2; ++i) {  // each by both names
        Archive& a = *archives_[i / 2];
        const std::string& as = i % 2 ? low : entry;
        grf::Archive::Stored stored;
        {
            win::Locked l(lock_.its);
            if (!open(a)) continue;
            if (!a.grf) {
                if (i % 2 && a.zip.has(low) && a.zip.read(low, out, why)) return true;
                continue;
            }
            if (!a.g.find(as) || !a.g.fetch(as, stored, why)) continue;
        }
        if (grf::Archive::unpack(stored, out, why)) return true;
    }
    return false;
}

}  // namespace uagfx::gpu
