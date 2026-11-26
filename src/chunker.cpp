#include "chunker.hpp"

#include <algorithm>

namespace logstat {

std::vector<Block> split_blocks(std::size_t size, std::size_t block_size) {
  block_size = std::max<std::size_t>(block_size, 1);
  std::vector<Block> blocks;
  blocks.reserve(size / block_size + 1);
  for (std::size_t begin = 0; begin < size; begin += block_size) {
    blocks.push_back({begin, std::min(size, begin + block_size)});
  }
  return blocks;
}

}  // namespace logstat
