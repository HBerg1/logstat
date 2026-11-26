#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

#include "report.hpp"
#include "test_util.hpp"
#include "timeutil.hpp"

using namespace logstat;

TEST(Percentile, NearestRank) {
  const std::vector<std::uint32_t> v{10, 20, 30, 40, 50, 60, 70, 80, 90, 100};
  EXPECT_EQ(percentile_nearest_rank(v, 50), 50U);   // ceil(0,5*10) = rang 5
  EXPECT_EQ(percentile_nearest_rank(v, 95), 100U);  // ceil(9,5) = rang 10
  EXPECT_EQ(percentile_nearest_rank(v, 99), 100U);
  EXPECT_EQ(percentile_nearest_rank(v, 1), 10U);
  EXPECT_EQ(percentile_nearest_rank(v, 100), 100U);
  const std::vector<std::uint32_t> one{7};
  EXPECT_EQ(percentile_nearest_rank(one, 50), 7U);
  EXPECT_EQ(percentile_nearest_rank(one, 99), 7U);
}

TEST(Summarize, TopUrlsTieBreakAndTruncation) {
  Stats s;
  for (const char* u : {"/b", "/a", "/c", "/a", "/b", "/z"}) s.add({u, 0, 1, 200, false});
  const Summary sum = summarize(s, 2);
  ASSERT_EQ(sum.top_urls.size(), 2U);
  EXPECT_EQ(sum.top_urls[0], (UrlRow{"/a", 2}));  // égalité 2-2 : ordre alphabétique
  EXPECT_EQ(sum.top_urls[1], (UrlRow{"/b", 2}));
  EXPECT_EQ(summarize(s, 100).top_urls.size(), 4U);
}

TEST(Summarize, MinutesSortedAndLatency) {
  Stats s;
  s.add({"/a", 20, 3000, 200, false});
  s.add({"/a", 10, 1000, 500, false});
  s.add({"/a", 10, 2000, 200, false});
  const Summary sum = summarize(s, 10);
  ASSERT_EQ(sum.minutes.size(), 2U);
  EXPECT_EQ(sum.minutes[0], (MinuteRow{10, 2, 1}));
  EXPECT_EQ(sum.minutes[1], (MinuteRow{20, 1, 0}));
  if (!sum.latency) {
    FAIL() << "latence absente";
    return;
  }
  const LatencySummary lat = *sum.latency;
  EXPECT_DOUBLE_EQ(lat.mean_us, 2000.0);
  EXPECT_EQ(lat.p50_us, 2000U);
  EXPECT_EQ(lat.max_us, 3000U);
}

TEST(Summarize, EmptyStatsHaveNoLatency) {
  Stats s;
  const Summary sum = summarize(s, 10);
  EXPECT_FALSE(sum.latency.has_value());
  EXPECT_NE(format_text(sum).find("n/a"), std::string::npos);
  EXPECT_NE(format_json(sum).find("\"latency_ms\": null"), std::string::npos);
}

TEST(Format, MinuteString) {
  EXPECT_EQ(format_minute(0), "1970-01-01 00:00");
  EXPECT_EQ(format_minute(days_from_civil(2026, 11, 26) * 1440 + std::int64_t{14 * 60 + 3}),
            "2026-11-26 14:03");
}

TEST(Format, TextContainsKeyFacts) {
  Stats s;
  s.add({"/api", days_from_civil(2026, 11, 26) * 1440, 12345, 503, false});
  s.count_invalid();
  const std::string t = format_text(summarize(s, 10));
  EXPECT_NE(t.find("Lignes : 2 (valides : 1, invalides : 1)"), std::string::npos);
  EXPECT_NE(t.find("503"), std::string::npos);
  EXPECT_NE(t.find("2026-11-26 00:00"), std::string::npos);
  EXPECT_NE(t.find("100.00 %"), std::string::npos);
  EXPECT_NE(t.find("/api"), std::string::npos);
  EXPECT_NE(t.find("p50 12.345"), std::string::npos);
}

TEST(Format, JsonEscapesUrls) {
  Stats s;
  s.add({"/a\"b\\c\x01\xC3\xA9", 0, 1000, 200, false});
  const std::string j = format_json(summarize(s, 10));
  EXPECT_NE(j.find("\"url\": \"/a\\\"b\\\\c\\u0001\\u00c3\\u00a9\""), std::string::npos) << j;
}

// La sélection (nth_element) doit donner les mêmes valeurs qu'un tri complet.
TEST(Summarize, SelectionMatchesFullSort) {
  Stats s;
  std::uint32_t x = 12345;
  for (int i = 0; i < 1000; ++i) {
    x = x * 1664525U + 1013904223U;
    s.add({"/a", 0, x % 5000, 200, false});
  }
  std::vector<std::uint32_t> sorted = s.latencies;
  std::ranges::sort(sorted);
  const Summary sum = summarize(s, 1);
  if (!sum.latency) {
    FAIL() << "latence absente";
    return;
  }
  EXPECT_EQ(sum.latency->p50_us, percentile_nearest_rank(sorted, 50));
  EXPECT_EQ(sum.latency->p95_us, percentile_nearest_rank(sorted, 95));
  EXPECT_EQ(sum.latency->p99_us, percentile_nearest_rank(sorted, 99));
  EXPECT_EQ(sum.latency->max_us, sorted.back());
}

TEST(Summarize, SelectionOnTinyInputs) {
  for (std::uint32_t n = 1; n <= 5; ++n) {
    Stats s;
    for (std::uint32_t i = n; i >= 1; --i) s.add({"/a", 0, i * 10, 200, false});
    const Summary sum = summarize(s, 1);
    if (!sum.latency) {
      FAIL() << "latence absente";
      return;
    }
    EXPECT_EQ(sum.latency->max_us, n * 10);
    EXPECT_EQ(sum.latency->p99_us, n * 10);
    EXPECT_EQ(sum.latency->p50_us, ((n + 1) / 2) * 10);
  }
}
