#include <gtest/gtest.h>

#include "chunker.hpp"

TEST(Chunker, CoversRangeExactlyOnce) {
  for (std::size_t size : {0U, 1U, 2U, 7U, 100U, 101U}) {
    for (std::size_t bs : {0U, 1U, 2U, 3U, 7U, 50U, 1000U}) {
      const auto blocks = logstat::split_blocks(size, bs);
      std::size_t expected_begin = 0;
      for (const auto& b : blocks) {
        EXPECT_EQ(b.begin, expected_begin);
        EXPECT_GT(b.end, b.begin);
        EXPECT_LE(b.end - b.begin, bs == 0 ? 1U : bs);
        expected_begin = b.end;
      }
      EXPECT_EQ(expected_begin, size);
    }
  }
}
