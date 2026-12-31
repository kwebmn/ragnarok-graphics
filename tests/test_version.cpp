#include <cstring>

#include "core/version.hpp"
#include "test.hpp"

TEST(version_is_3_0_29_beta_53) { CHECK(std::strcmp(uagfx::kVersion, "3.0.29-beta.53") == 0); }
