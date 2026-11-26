#include <gtest/gtest.h>

#include "version.hpp"

TEST(Version, NotEmpty) { EXPECT_FALSE(logstat::version().empty()); }
