#include "core/map_wishes.hpp"

namespace uagfx::mapwishes {

bool Settings::same(const Settings& o) const {
    return ownGround == o.ownGround && roomWalls == o.roomWalls && walls == o.walls && flatWalls == o.flatWalls &&
           outskirtsRelief == o.outskirtsRelief && nearRing == o.nearRing && easeSeams == o.easeSeams &&
           realTowns == o.realTowns && seamsByPortals == o.seamsByPortals && farMaps == o.farMaps &&
           worldSea == o.worldSea && farTextures == o.farTextures && landPast == o.landPast &&
           inGame == o.inGame;
}

Part partOf(const Settings& s, const Kind& map) {
    if (s.ownGround) return Part::Whole;
    if (!map.outdoors) return s.walls && s.roomWalls ? Part::Walls : Part::None;
    return keepsAlone(s) && (map.neighbours || s.inGame) ? Part::Ring : Part::None;
}

bool groundAgain(const Settings& was, const Settings& now, const Kind& map) {
    const Part part = partOf(now, map);
    if (part == Part::None) return false;
    if (part != partOf(was, map)) return true;
    if (!map.outdoors) return now.roomWalls != was.roomWalls;
    if (now.outskirtsRelief != was.outskirtsRelief) return true;
    if (!map.neighbours && !now.inGame) return false;
    if (now.nearRing != was.nearRing) return true;
    return now.nearRing && (now.easeSeams != was.easeSeams || now.realTowns != was.realTowns ||
                            now.seamsByPortals != was.seamsByPortals || now.farMaps != was.farMaps ||
                            now.worldSea != was.worldSea || (now.farMaps && now.farTextures != was.farTextures));
}

}  // namespace uagfx::mapwishes
