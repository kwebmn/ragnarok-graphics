#pragma once
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/trodden_paths.hpp"

namespace uagfx::gpu {

class MapWorld;

// 3.0.25-beta.3 (Reddit 9.12, a player's remake: «created paths connecting the map portals»; the owner «бери все»):
// the trodden paths of the map shown ([effects] trodden_paths, trodden_grass), made on a thread of their own - its
// .gat read from the game's files (the cells one walks on, the ground's heights), its warps (the driver's reference,
// Msg::MapWarps) joined over them, its painted roads (MapWorld's bare cells) cheaper to walk (core/trodden_paths).
class TroddenWorker {
public:
    struct Made {
        std::string map;
        trodden::Mask mask;
        std::vector<float> texels;  // the card's (trodden::texels): the tread, the ground's height
        // 3.0.25-beta.35: four floats a cell (snowdrifts::texels) - the drifts by the obstacles third, the posts' heaps
        // fourth (put once MapWorld has read the posts' feet and its axes are known)
    };
    TroddenWorker();
    ~TroddenWorker();
    TroddenWorker(const TroddenWorker&) = delete;
    TroddenWorker& operator=(const TroddenWorker&) = delete;

    // The render thread, all of them
    void setGameDir(const std::string& dir);
    void setWarps(const std::string& map, std::vector<std::pair<int, int>> warps);  // the driver's (Msg::MapWarps)
    void newMap(const std::string& map);  // Renderer::setMap: the paths before gone
    // Each frame: once `wanted`, the map's warps here and its painted roads known (or kRoadsWait gone by), its paths
    // asked of the thread; a finished one taken
    void poll(bool wanted, const MapWorld& world);
    const Made* made() const { return made_.get(); }  // the map's paths once made, else nullptr
    bool fresh() const { return fresh_; }             // made since the card last took them (uploaded())
    unsigned serial() const { return serial_; }       // changes as made() does (the grass's cells kept by it)
    void uploaded() { fresh_ = false; }
    static constexpr unsigned kRoadsWait = 8000;      // ms: the map's roads waited for (MapWorld reads them)
    // Each .gat cell (row by row, y north) a painted road - its ground's own texture not green (MapWorld::bareAt at
    // its middle) - or empty when not known
    static std::vector<uint8_t> roadsOf(const MapWorld& world);

    struct Shared;  // trodden_worker.cpp's

private:
    void ask(const std::string& map, std::vector<std::pair<int, int>> warps, std::vector<uint8_t> road);
    std::shared_ptr<const Made> take(const std::string& map);
    void putPosts(const MapWorld& world);  // 3.0.25-beta.35: the posts' heaps into a copy of made_'s texels
    std::shared_ptr<Shared> shared_;  // the thread holds it too: the renderer may go while it works
    std::string map_, warpsMap_;
    std::vector<std::pair<int, int>> warps_;
    bool asked_ = false, fresh_ = false;
    bool postsPut_ = false;  // 3.0.25-beta.35
    unsigned serial_ = 1;
    unsigned long long since_ = 0;  // the map's start (GetTickCount64)
    std::shared_ptr<const Made> made_;
};

}  // namespace uagfx::gpu
