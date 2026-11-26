#include <gtest/gtest.h>

#include "file_source.hpp"
#include "test_util.hpp"

using logstat::MappedFile;

TEST(MappedFile, ReadsContent) {
  const TempFile f("mapped", "hello\nworld");
  const auto m = MappedFile::open(f.path());
  ASSERT_TRUE(m.has_value());
  EXPECT_EQ(m->view(), "hello\nworld");
}

TEST(MappedFile, EmptyFile) {
  const TempFile f("empty", "");
  const auto m = MappedFile::open(f.path());
  ASSERT_TRUE(m.has_value());
  EXPECT_TRUE(m->view().empty());
}

TEST(MappedFile, MoveTransfersOwnership) {
  const TempFile f("move", "abc");
  auto m = MappedFile::open(f.path());
  ASSERT_TRUE(m.has_value());
  MappedFile moved = std::move(*m);
  EXPECT_EQ(moved.view(), "abc");
  EXPECT_TRUE(m->view().empty());
}

TEST(MappedFile, MissingFileAndDirectoryFail) {
  EXPECT_FALSE(MappedFile::open("/nonexistent/logstat-nope").has_value());
  EXPECT_FALSE(MappedFile::open(std::filesystem::temp_directory_path()).has_value());
}
