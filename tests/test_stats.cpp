#include <gtest/gtest.h>

#include "line_parser.hpp"
#include "stats.hpp"
#include "test_util.hpp"

using logstat::Record;
using logstat::Stats;

namespace {
Record rec(std::string_view url, std::uint16_t status, std::uint32_t us, std::int64_t minute) {
  return Record{url, minute, us, status, false};
}
}  // namespace

TEST(Stats, AddCountsEverything) {
  Stats s;
  s.add(rec("/a", 200, 100, 5));
  s.add(rec("/a", 503, 300, 5));
  s.add(rec("/b", 200, 200, 6));
  s.count_invalid();
  EXPECT_EQ(s.lines, 4U);
  EXPECT_EQ(s.valid, 3U);
  EXPECT_EQ(s.invalid, 1U);
  EXPECT_EQ(s.by_status[200], 2U);
  EXPECT_EQ(s.by_status[503], 1U);
  EXPECT_EQ(s.minutes.at(5).requests, 2U);
  EXPECT_EQ(s.minutes.at(5).errors, 1U);
  EXPECT_EQ(s.urls.at("/a"), 2U);
  EXPECT_EQ(s.latency_sum_us, 600U);
}

TEST(Stats, MergeIsCommutativeAndMatchesSingleStats) {
  Stats a;
  Stats b;
  Stats all;
  const Record rs[] = {rec("/a", 200, 5, 1), rec("/b", 500, 9, 2), rec("/a", 404, 1, 2),
                       rec("/c", 200, 7, 3)};
  for (std::size_t i = 0; i < 4; ++i) {
    (i % 2 == 0 ? a : b).add(rs[i]);
    all.add(rs[i]);
  }
  b.count_invalid();
  all.count_invalid();

  Stats ab;
  ab.merge(a);
  ab.merge(b);
  Stats ba;
  ba.merge(b);
  ba.merge(a);
  ab.finalize();
  ba.finalize();
  all.finalize();
  EXPECT_EQ(ab, ba);
  EXPECT_EQ(ab, all);
}
