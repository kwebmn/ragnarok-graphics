#include <cstring>

#include "core/version.hpp"
#include "test.hpp"

TEST(version_is_3_0_27_beta_78) { CHECK(std::strcmp(uagfx::kVersion, "3.0.27-beta.78") == 0); }
