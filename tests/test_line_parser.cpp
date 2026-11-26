#include <gtest/gtest.h>

#include <string>

#include "line_parser.hpp"
#include "test_util.hpp"
#include "timeutil.hpp"

using logstat::parse_line;
using logstat::ParseError;

TEST(LineParser, ValidLine) {
  const auto r = parse_line(kGoodLine);
  ASSERT_TRUE(r.has_value());
  EXPECT_EQ(r->url, "/api/items");  // query string retirée
  EXPECT_EQ(r->status, 200);
  EXPECT_EQ(r->latency_us, 42000U);
  EXPECT_FALSE(r->latency_saturated);
  const auto expected_minute =
      logstat::days_from_civil(2026, 11, 26) * 1440 + std::int64_t{14 * 60 + 3};
  EXPECT_EQ(r->minute, expected_minute);
}

TEST(LineParser, BytesDash) {
  EXPECT_TRUE(
      parse_line(R"(192.0.2.1 - - [01/Jan/2026:00:00:00 +0000] "GET / HTTP/1.1" 304 - 0.001)"));
}

TEST(LineParser, DurationVariants) {
  const auto with = [](const char* d) {
    return parse_line(
        std::string(R"(192.0.2.1 - - [01/Jan/2026:00:00:00 +0000] "GET / HTTP/1.1" 200 1 )") + d);
  };
  EXPECT_EQ(with("0")->latency_us, 0U);
  EXPECT_EQ(with("12")->latency_us, 12000000U);
  EXPECT_EQ(with("0.0000005")->latency_us, 1U);  // arrondi au µs
  EXPECT_EQ(with("0.0000004")->latency_us, 0U);
  EXPECT_EQ(with("1.250")->latency_us, 1250000U);
  const auto big = with("99999");
  ASSERT_TRUE(big.has_value());
  EXPECT_TRUE(big->latency_saturated);
  EXPECT_EQ(big->latency_us, 4294967295U);
  const auto at_limit = with("4294.967295");
  EXPECT_FALSE(at_limit->latency_saturated);
  EXPECT_EQ(at_limit->latency_us, 4294967295U);
  EXPECT_TRUE(with("4294.967296")->latency_saturated);
}

TEST(LineParser, InvalidLines) {
  const std::string head = R"(192.0.2.1 - - [01/Jan/2026:00:00:00 +0000] )";
  const char* bad[] = {
      "",
      "garbage",
      "192.0.2.1 - - [01/Jan/2026:00:00:00 +0000]",                                // tronquée
      R"(192.0.2.1 - - [32/Jan/2026:00:00:00 +0000] "GET / HTTP/1.1" 200 1 0.1)",  // jour
      R"(192.0.2.1 - - [29/Feb/2025:00:00:00 +0000] "GET / HTTP/1.1" 200 1 0.1)",  // non bissextile
      R"(192.0.2.1 - - [01/Foo/2026:00:00:00 +0000] "GET / HTTP/1.1" 200 1 0.1)",  // mois
      R"(192.0.2.1 - - [01/Jan/2026:24:00:00 +0000] "GET / HTTP/1.1" 200 1 0.1)",  // heure
      R"(192.0.2.1 - - [01/Jan/2026:00:00:00 +0000] "GET /" 200 1 0.1)",           // pas de proto
      R"(192.0.2.1 - - [01/Jan/2026:00:00:00 +0000] "get / HTTP/1.1" 200 1 0.1)",  // méthode
      R"(192.0.2.1 - - [01/Jan/2026:00:00:00 +0000] "GET / HTTP/1.1" 999 1 0.1)",  // statut
      R"(192.0.2.1 - - [01/Jan/2026:00:00:00 +0000] "GET / HTTP/1.1" 099 1 0.1)",
      R"(192.0.2.1 - - [01/Jan/2026:00:00:00 +0000] "GET / HTTP/1.1" 20 1 0.1)",
      R"(192.0.2.1 - - [01/Jan/2026:00:00:00 +0000] "GET / HTTP/1.1" 200 x 0.1)",  // octets
      R"(192.0.2.1 - - [01/Jan/2026:00:00:00 +0000] "GET / HTTP/1.1" 200 1 abc)",  // durée
      R"(192.0.2.1 - - [01/Jan/2026:00:00:00 +0000] "GET / HTTP/1.1" 200 1 -1)",
      R"(192.0.2.1 - - [01/Jan/2026:00:00:00 +0000] "GET / HTTP/1.1" 200 1 0.1 extra)",
      R"(192.0.2.1 - - [01/Jan/2026:00:00:00 +0000] "GET ?q HTTP/1.1" 200 1 0.1)",  // url vide
  };
  for (const char* line : bad) {
    EXPECT_FALSE(parse_line(line).has_value()) << "devrait être invalide : " << line;
  }
  (void)head;
}

TEST(LineParser, ControlCharactersAreInvalid) {
  std::string with_nul(kGoodLine);
  with_nul[30] = '\0';
  const auto r = parse_line(with_nul);
  ASSERT_FALSE(r.has_value());
  EXPECT_EQ(r.error(), ParseError::ControlChar);
  std::string with_tab(kGoodLine);
  with_tab[40] = '\t';
  EXPECT_FALSE(parse_line(with_tab).has_value());
}

TEST(LineParser, TooLongLineIsInvalid) {
  const std::string huge(logstat::kMaxLineSize + 1, 'a');
  const auto r = parse_line(huge);
  ASSERT_FALSE(r.has_value());
  EXPECT_EQ(r.error(), ParseError::TooLong);
}

TEST(TimeUtil, RoundTripAndLeapYears) {
  for (int64_t d = -1000; d < 30000; d += 7) {
    const auto c = logstat::civil_from_days(d);
    EXPECT_EQ(logstat::days_from_civil(c.year, c.month, c.day), d);
  }
  EXPECT_EQ(logstat::days_from_civil(1970, 1, 1), 0);
  EXPECT_EQ(logstat::days_in_month(2024, 2), 29U);
  EXPECT_EQ(logstat::days_in_month(2100, 2), 28U);
  EXPECT_EQ(logstat::days_in_month(2000, 2), 29U);
}
