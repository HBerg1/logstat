#include <gtest/gtest.h>

#include <sstream>
#include <string>
#include <vector>

#include "cli.hpp"
#include "loggen_lib.hpp"
#include "test_util.hpp"

namespace {
struct Result {
  int code;
  std::string out;
  std::string err;
};
Result run(std::vector<std::string_view> args) {
  std::ostringstream out;
  std::ostringstream err;
  const int code = logstat::run_cli(args, out, err);
  return {code, out.str(), err.str()};
}
}  // namespace

TEST(Cli, ParsesOptions) {
  const std::vector<std::string_view> args{"a.log", "--threads",    "4", "--format=json",
                                           "b.log", "--top",        "3", "--model",
                                           "pool",  "--block-size", "99"};
  const auto o = logstat::parse_args(args);
  ASSERT_TRUE(o.has_value());
  EXPECT_EQ(o->files, (std::vector<std::string>{"a.log", "b.log"}));
  EXPECT_EQ(o->threads, 4U);
  EXPECT_EQ(o->format, logstat::Format::Json);
  EXPECT_EQ(o->top, 3U);
  EXPECT_EQ(o->model, logstat::Model::Pool);
  EXPECT_EQ(o->block_size, 99U);
}

TEST(Cli, Defaults) {
  const std::vector<std::string_view> args{"a.log"};
  const auto o = logstat::parse_args(args);
  ASSERT_TRUE(o.has_value());
  EXPECT_GE(o->threads, 1U);
  EXPECT_EQ(o->top, 10U);
  EXPECT_EQ(o->format, logstat::Format::Text);
}

TEST(Cli, UsageErrorsReturn1) {
  for (const auto& args : std::vector<std::vector<std::string_view>>{
           {},                       // aucun fichier
           {"a", "--threads"},       // valeur manquante
           {"a", "--threads", "0"},  // < 1
           {"a", "--threads", "x"},
           {"a", "--top", "-1"},
           {"a", "--format", "xml"},
           {"a", "--nope"},
           {"a", "-z"},
       }) {
    const Result r = run(args);
    EXPECT_EQ(r.code, 1);
    EXPECT_TRUE(r.out.empty());
    EXPECT_FALSE(r.err.empty());
  }
}

TEST(Cli, MissingFileReturns2WithoutOutput) {
  const TempFile ok("cli-ok", kGoodLine);
  const std::string p = ok.path().string();
  const Result r = run({p, "/nonexistent/logstat-nope"});
  EXPECT_EQ(r.code, 2);
  EXPECT_TRUE(r.out.empty());
  EXPECT_NE(r.err.find("logstat-nope"), std::string::npos);
}

TEST(Cli, HelpAndVersion) {
  EXPECT_EQ(run({"--help"}).code, 0);
  EXPECT_NE(run({"--help"}).out.find("Usage"), std::string::npos);
  EXPECT_EQ(run({"--version"}).code, 0);
}

TEST(Cli, EmptyFileSucceeds) {
  const TempFile f("cli-empty", "");
  const Result r = run({f.path().string(), "--format", "json"});
  EXPECT_EQ(r.code, 0);
  EXPECT_NE(r.out.find("\"lines\": 0"), std::string::npos);
  EXPECT_NE(r.out.find("null"), std::string::npos);
}

TEST(Cli, MultipleFilesAreAggregatedAndThreadCountDoesNotChangeOutput) {
  const std::string a = logstat::tools::generate_log_string(3000, 1);
  const std::string b = logstat::tools::generate_log_string(2000, 2);
  const TempFile fa("cli-a", a);
  const TempFile fb("cli-b", b);
  const std::string pa = fa.path().string();
  const std::string pb = fb.path().string();
  const Result one = run({pa, pb, "--threads", "1", "--format", "json"});
  ASSERT_EQ(one.code, 0);
  EXPECT_NE(one.out.find("\"lines\": 5000"), std::string::npos);
  for (const char* model : {"blocks", "pool", "static", "sequential"}) {
    for (const char* n : {"2", "4", "8"}) {
      const Result r = run(
          {pa, pb, "--threads", n, "--model", model, "--block-size", "4096", "--format", "json"});
      EXPECT_EQ(r.code, 0);
      EXPECT_EQ(r.out, one.out) << model << " n=" << n;
    }
  }
  EXPECT_EQ(run({pa, pb, "--threads", "3"}).out, run({pa, pb, "--threads", "1"}).out);
}
