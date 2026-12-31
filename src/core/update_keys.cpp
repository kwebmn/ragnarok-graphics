#include "core/update_keys.hpp"

#include "core/update_sign.hpp"

namespace uagfx::update {

// Alone in its file: the tests stand their own key in its place (tests/test_update_sign.cpp)
const std::vector<ed25519::Key>& ourKeys() {
    static const std::vector<ed25519::Key> keys = {kUpdateKey, kSpareKey};
    return keys;
}

}  // namespace uagfx::update
