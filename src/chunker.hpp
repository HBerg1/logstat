#pragma once
#include <cstddef>
#include <vector>

namespace logstat {

// Plage d'octets [begin, end). Un bloc POSSÈDE les lignes qui COMMENCENT dans sa plage
// (voir process_block) : les frontières n'ont pas besoin d'être alignées sur les lignes.
struct Block {
  std::size_t begin;
  std::size_t end;
};

// Découpe [0, size) en blocs consécutifs d'au plus `block_size` octets (block_size 0 -> 1).
[[nodiscard]] std::vector<Block> split_blocks(std::size_t size, std::size_t block_size);

}  // namespace logstat
