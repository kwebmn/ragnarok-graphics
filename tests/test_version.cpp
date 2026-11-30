#include <cstring>

#include "core/version.hpp"
#include "test.hpp"

TEST(version_is_3_0_24_beta_99) { CHECK(std::strcmp(uagfx::kVersion, "3.0.24-beta.99") == 0); }
