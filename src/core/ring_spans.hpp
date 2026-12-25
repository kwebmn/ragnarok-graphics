#pragma once
#include <cstdint>
#include <vector>

#include "core/near_ring.hpp"
#include "core/ring_stands.hpp"
#include "core/rsm.hpp"
#include "core/rsw.hpp"

// 3.0.27-beta.68 (F165; mjolnir_04 384,174 E, where players come out of mjolnir_05): a neighbour's bridge over the seam
// lost its pieces over our cells (they are ours there), and its end hung in the sky before the player - the two maps'
// banks lie apart. 42 ends cut so hung over 6 up in the 180 rings:
// - 23 come down evenly, by the same balance as all that hangs (ringstands::changesOf), to our own bridge that goes on
//   from it or else to the ground past it, from where its own map's ground holds it, or from its far end where nothing
//   does (Mjolnir's footbridges, Payon's of stone);
// - 14 are held by posts: rails (ein_fild04's, 130 over ein_fild03) go on no further than to the joint by the first of
//   them - 13 pieces left out;
// - 5 stay: Amatsu's bridge would fall by over kSteepest of its length, the rest are no bridges
namespace uagfx::ringspans {

struct Ends {
    std::vector<ringstands::Land> lands;  // the ends that come down, and where each of them is held
    std::vector<uint8_t> out;             // those left out now: as given, and past the first posts
};
// our own map's models, `files` theirs (null: not drawn); what to add to a place of theirs for the neighbour's measure
struct Ours {
    const std::vector<rsw::Model>* models = nullptr;
    const std::vector<const rsm::Model*>* files = nullptr;
    float x = 0.0f, y = 0.0f, z = 0.0f;
};
// models: the neighbour's, by its own measure, those left out by their place too (`out` 1); files: theirs (null: not
// drawn); changes: where changesOf lays them without this
Ends endsOf(const nearring::Merged& m, const ringstands::Place& p, const std::vector<rsw::Model>& models,
            const std::vector<const rsm::Model*>& files, const std::vector<uint8_t>& out,
            const std::vector<ringstands::Change>& changes, const Ours& ours);

}  // namespace uagfx::ringspans
