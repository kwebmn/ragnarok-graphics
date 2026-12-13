#include <cstring>

#include "core/version.hpp"
#include "test.hpp"

TEST(version_is_3_0_26_beta_5) { CHECK(std::strcmp(uagfx::kVersion, "3.0.26-beta.5") == 0); }
