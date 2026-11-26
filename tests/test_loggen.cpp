#include <gtest/gtest.h>

#include <sstream>

#include "analyzer.hpp"
#include "loggen_lib.hpp"

using logstat::tools::generate_log_string;

TEST(Loggen, SameSeedSameBytes) {
  EXPECT_EQ(generate_log_string(2000, 42), generate_log_string(2000, 42));
  EXPECT_NE(generate_log_string(2000, 42), generate_log_string(2000, 43));
}

TEST(Loggen, MostlyValidAndCountsMatch) {
  const std::string log = generate_log_string(20000, 7);
  const auto s = logstat::analyze_sequential(log);
  EXPECT_EQ(s.lines, 20000U);
  EXPECT_EQ(s.valid + s.invalid, s.lines);
  EXPECT_GT(s.invalid, 0U);
  EXPECT_LT(s.invalid, 200U);  // ~0,1 % attendu
}
