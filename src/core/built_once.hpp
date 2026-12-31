#pragma once
#include <cstdint>

namespace uagfx {

// 3.0.29-beta.44 (the audit of 31.12, task 5): a list built of many settings - built again when what it is made of
// has changed, and once a second at least (what cannot be asked cheaply: a download's progress, a folder's files).
// «Settings» built its 250 rows seven times a second, and each frame for 0.7 s after a click: 10-30 ms a frame on
// players' computers.
template <class Of>
class BuiltOnce {
public:
    static constexpr uint64_t kEveryMs = 1000;
    bool due(const Of& of, uint64_t ms) {
        if (made_ && of == of_ && ms - at_ < kEveryMs) return false;
        made_ = true, of_ = of, at_ = ms;
        return true;
    }
    void again() { made_ = false; }  // whatever it is made of: at the next ask
    const Of& of() const { return of_; }

private:
    Of of_{};
    uint64_t at_ = 0;
    bool made_ = false;
};

}  // namespace uagfx
