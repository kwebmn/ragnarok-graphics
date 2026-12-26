#include <cstring>

#include "core/version.hpp"
#include "test.hpp"

TEST(version_is_3_0_27_beta_76) { CHECK(std::strcmp(uagfx::kVersion, "3.0.27-beta.76") == 0); }
