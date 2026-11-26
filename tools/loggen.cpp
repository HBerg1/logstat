// Générateur de logs de test : loggen <fichier> [--lines N] [--seed S]
#include <charconv>
#include <fstream>
#include <iostream>
#include <string_view>

#include "loggen_lib.hpp"

namespace {
bool parse_u64(std::string_view s, std::uint64_t& out) {
  const auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), out);
  return ec == std::errc{} && p == s.data() + s.size();
}
}  // namespace

int main(int argc, char** argv) {
  std::string_view path;
  std::uint64_t lines = 1'000'000;
  std::uint64_t seed = 42;
  for (int i = 1; i < argc; ++i) {
    const std::string_view a = argv[i];
    if ((a == "--lines" || a == "--seed") && i + 1 < argc) {
      if (!parse_u64(argv[++i], a == "--lines" ? lines : seed)) {
        std::cerr << "loggen : valeur invalide pour " << a << '\n';
        return 1;
      }
    } else if (path.empty() && !a.starts_with("--")) {
      path = a;
    } else {
      std::cerr << "Usage : loggen <fichier> [--lines N] [--seed S]\n";
      return 1;
    }
  }
  if (path.empty()) {
    std::cerr << "Usage : loggen <fichier> [--lines N] [--seed S]\n";
    return 1;
  }
  std::ofstream out{std::string(path), std::ios::binary};
  if (!out) {
    std::cerr << "loggen : écriture impossible : " << path << '\n';
    return 2;
  }
  logstat::tools::generate_log(out, lines, seed);
  out.flush();
  return out ? 0 : 2;
}
