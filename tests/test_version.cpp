#include <cstring>

#include "core/version.hpp"
#include "test.hpp"

TEST(version_is_3_0_25_beta_19) { CHECK(std::strcmp(uagfx::kVersion, "3.0.25-beta.19") == 0); }
