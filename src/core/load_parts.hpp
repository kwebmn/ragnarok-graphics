#pragma once
#include <cstdint>
#include <string>

// 3.0.27-beta.72 (F176; .71 on TestHD 26.12: the pauses of a map's load used once in 7 loads, and at the gates the
// game's thread stood a quarter of its load before a full bridge): what the renderer's thread did from a map's name to
// the map's first picture - waited for the game's next message, made the textures the game asked for, played its
// records, showed its pictures, put the new world up -, and what stood inside of that: the old map let go, the card
// waited for, the pictures' texels written ... One line of the log a load: who holds it, and has it pauses at all
namespace uagfx::loadparts {

enum class Part : uint8_t { Waiting, Textures, Records, Shown, World, Rest };  // one after another: all of its time
enum class Note : uint8_t { Texels, Looks, LetGo, Card, Taken };               // inside of them

class Load {
public:
    void begin(const std::string& map, double nowMs);  // "": no map loads
    bool going() const { return !map_.empty(); }
    void step(Part part, double nowMs);  // the time since the last step (or the beginning) was this part's
    void note(Note note, double ms, uint32_t count);
    // The map's first picture is here, the time since the last step was its own: the line's words ("" with no load)
    std::string end(double nowMs);

private:
    static constexpr int kParts = 6, kNotes = 5;
    struct Sum {
        double ms = 0.0, longest = 0.0;
        uint32_t count = 0;
    };
    std::string map_;
    double from_ = 0.0, last_ = 0.0;
    Sum parts_[kParts], notes_[kNotes];
};

}  // namespace uagfx::loadparts
