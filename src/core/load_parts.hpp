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
// Inside of them; 3.0.27-beta.75 (F180): from Begun on told of the longest record alone
enum class Note : uint8_t { Texels, Looks, LetGo, Card, Taken, Room, Begun, Geometry, Draws, Given, Struck };

class Load {
public:
    void begin(const std::string& map, double nowMs);  // "": no map loads
    bool going() const { return !map_.empty(); }
    void step(Part part, double nowMs);  // the time since the last step (or the beginning) was this part's
    void note(Note note, double ms, uint32_t count);
    // The map's first picture is here, the time since the last step was its own: the line's words ("" with no load)
    std::string end(double nowMs);
    // 3.0.27-beta.75 (F180; .73 on TestHD 26.12: at the gates one record of a load 174 and 194 ms, nothing told what
    // stood in it): after end(), the longest record of 20 ms and more, by what was noted inside of it; "" with none
    const std::string& longest() const { return longest_; }

private:
    static constexpr int kParts = 6, kNotes = 11, kOfAll = 6;
    struct Sum {
        double ms = 0.0, longest = 0.0;
        uint32_t count = 0;
    };
    static std::string inside(const Sum* notes, int count);

    std::string map_, longest_;
    double from_ = 0.0, last_ = 0.0;
    Sum parts_[kParts], notes_[kNotes], own_[kNotes];  // own_: since the last step
    double recordMs_ = 0.0, recordAt_ = 0.0;           // the longest record, when it began
    Sum record_[kNotes];                               // and what was noted in it
};

}  // namespace uagfx::loadparts
