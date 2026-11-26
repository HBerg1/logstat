#pragma once
#include <cstddef>
#include <expected>
#include <iosfwd>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "analyzer.hpp"

namespace logstat {

enum class Format { Text, Json };

struct CliOptions {
  std::vector<std::string> files;
  std::size_t threads = 1;
  Format format = Format::Text;
  std::size_t top = 10;
  Model model = Model::Blocks;                           // option avancée --model
  std::size_t block_size = AnalyzeOptions{}.block_size;  // option avancée --block-size
  bool help = false;
  bool version = false;
};

[[nodiscard]] std::expected<CliOptions, std::string> parse_args(
    std::span<const std::string_view> args);

// Exécute la commande. Codes : 0 succès, 1 erreur d'usage, 2 fichier illisible.
int run_cli(std::span<const std::string_view> args, std::ostream& out, std::ostream& err);

}  // namespace logstat
