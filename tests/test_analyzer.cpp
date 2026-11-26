#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "analyzer.hpp"
#include "loggen_lib.hpp"
#include "test_util.hpp"

using logstat::AnalyzeOptions;
using logstat::Model;
using logstat::Stats;

namespace {
std::string lines_of(std::initializer_list<std::string_view> l, bool final_newline = true) {
  std::string s;
  for (const auto v : l) {
    s += v;
    s += '\n';
  }
  if (!final_newline && !s.empty()) s.pop_back();
  return s;
}
constexpr std::string_view kLineB =
    R"(192.0.2.2 - - [26/Nov/2026:14:04:00 +0000] "POST /login HTTP/1.1" 503 0 1.250)";
}  // namespace

TEST(Analyzer, EmptyInput) {
  const Stats s = logstat::analyze_sequential("");
  EXPECT_EQ(s.lines, 0U);
  EXPECT_EQ(s.valid, 0U);
}

TEST(Analyzer, BasicCounts) {
  const auto data = lines_of({kGoodLine, kLineB, "garbage", ""});
  const Stats s = logstat::analyze_sequential(data);
  EXPECT_EQ(s.lines, 4U);  // la ligne vide compte comme invalide
  EXPECT_EQ(s.valid, 2U);
  EXPECT_EQ(s.invalid, 2U);
  EXPECT_EQ(s.by_status[200], 1U);
  EXPECT_EQ(s.by_status[503], 1U);
}

TEST(Analyzer, LastLineWithoutNewline) {
  const auto data = lines_of({kGoodLine, kLineB}, /*final_newline=*/false);
  EXPECT_EQ(logstat::analyze_sequential(data).valid, 2U);
}

TEST(Analyzer, CrlfLineEndings) {
  std::string data = std::string(kGoodLine) + "\r\n" + std::string(kLineB) + "\r\n";
  const Stats s = logstat::analyze_sequential(data);
  EXPECT_EQ(s.valid, 2U);
  EXPECT_EQ(s.invalid, 0U);
}

TEST(Analyzer, LongLineIsInvalidNotFatal) {
  const std::string data =
      std::string(logstat::kMaxLineSize + 10, 'x') + "\n" + std::string(kGoodLine);
  const Stats s = logstat::analyze_sequential(data);
  EXPECT_EQ(s.lines, 2U);
  EXPECT_EQ(s.invalid, 1U);
  EXPECT_EQ(s.valid, 1U);
}

// Une ligne coupée entre deux blocs est traitée exactement une fois, quelle que soit la taille.
TEST(Analyzer, TinyBlocksGiveSameResultAsSequential) {
  const auto data = lines_of({kGoodLine, "garbage", kLineB, kGoodLine, "", kLineB}, false);
  const Stats ref = canon(logstat::analyze_sequential(data));
  for (const std::size_t bs : {1U, 2U, 3U, 7U, 50U, 1000U}) {
    for (const std::size_t n : {1U, 2U, 3U, 8U}) {
      EXPECT_EQ(canon(logstat::analyze_blocks(data, n, bs)), ref)
          << "blocks bs=" << bs << " n=" << n;
      EXPECT_EQ(canon(logstat::analyze_pool(data, n, bs)), ref) << "pool bs=" << bs << " n=" << n;
    }
  }
  for (const std::size_t n : {1U, 2U, 3U, 8U, 500U}) {
    EXPECT_EQ(canon(logstat::analyze_static(data, n)), ref) << "static n=" << n;
  }
}

TEST(Analyzer, ThreadsMoreThanBlocksOrBytes) {
  const std::string data(kGoodLine);
  const Stats ref = canon(logstat::analyze_sequential(data));
  EXPECT_EQ(canon(logstat::analyze_blocks(data, 64, 1U << 20)), ref);
  EXPECT_EQ(canon(logstat::analyze_pool(data, 64, 1U << 20)), ref);
  EXPECT_EQ(canon(logstat::analyze_static(data, 100000)), ref);
  EXPECT_EQ(logstat::analyze_blocks("", 8, 10).lines, 0U);
  EXPECT_EQ(logstat::analyze_pool("", 8, 10).lines, 0U);
  EXPECT_EQ(logstat::analyze_static("", 8).lines, 0U);
}

// Critère C1 : parallèle (N = 1, 2, 4, 8, nombre de cœurs) identique au mono-thread.
TEST(Analyzer, ParallelEqualsSequentialOnGeneratedLog) {
  const std::string data = logstat::tools::generate_log_string(30000, 1234);
  const Stats ref = canon(logstat::analyze_sequential(data));
  ASSERT_GT(ref.valid, 29000U);
  std::vector<std::size_t> counts{1, 2, 4, 8, std::max(1U, std::thread::hardware_concurrency())};
  for (const Model model : {Model::Blocks, Model::Pool, Model::Static, Model::Sequential}) {
    for (const std::size_t n : counts) {
      for (const std::size_t bs : {std::size_t{4096}, std::size_t{100000}, std::size_t{1} << 22}) {
        const AnalyzeOptions o{model, n, bs};
        EXPECT_EQ(canon(logstat::analyze(data, o)), ref)
            << "model=" << static_cast<int>(model) << " n=" << n << " bs=" << bs;
      }
    }
  }
}
