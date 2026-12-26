#include <cstring>

#include "core/version.hpp"
#include "test.hpp"

TEST(version_is_3_0_27_beta_80) { CHECK(std::strcmp(uagfx::kVersion, "3.0.27-beta.80") == 0); }
