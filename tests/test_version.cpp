#include <cstring>

#include "core/version.hpp"
#include "test.hpp"

TEST(version_is_3_0_29_beta_40) { CHECK(std::strcmp(uagfx::kVersion, "3.0.29-beta.40") == 0); }
