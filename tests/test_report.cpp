#include <gtest/gtest.h>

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
