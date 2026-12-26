#pragma once
#include <cstdint>
#include <type_traits>
#include <vector>

namespace uagfx {

// 3.0.27-beta.74 (F179: 9.3 ms of the renderer's thread a picture in Prontera with the maps round it, the character
// standing still): what a thing drawn each picture was made of - the camera, the fog, the switches - as a row of bytes.
// While the row is as it was, so is the thing: drawn again, not made again
class MadeOf {
public:
    MadeOf& begin() {
        now_.clear();
        return *this;
    }
    template <class T>
    MadeOf& with(const T& part) {
        using One = std::remove_all_extents_t<T>;
        static_assert(std::is_arithmetic_v<One> || std::is_enum_v<One>, "no struct: the bytes between its members");
        const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&part);
        now_.insert(now_.end(), bytes, bytes + sizeof part);
        return *this;
    }
    bool same() {  // as the row before it; the next one is compared with this
        last_.swap(now_);
        return last_ == now_;
    }
    void forget() { last_.clear(); }

private:
    std::vector<uint8_t> now_, last_;
};

}  // namespace uagfx
