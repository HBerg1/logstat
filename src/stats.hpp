#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "line_parser.hpp"

namespace logstat {

struct StringHash {
  using is_transparent = void;  // permet find(string_view) sans construire de std::string
  std::size_t operator()(std::string_view s) const noexcept {
    return std::hash<std::string_view>{}(s);
  }
};
using UrlCounts = std::unordered_map<std::string, std::uint64_t, StringHash, std::equal_to<>>;

struct MinuteCount {
  std::uint64_t requests = 0;
  std::uint64_t errors = 0;  // statut >= 500
  bool operator==(const MinuteCount&) const = default;
};

// Agrégat PARTIEL. Un thread = un Stats : jamais partagé entre threads pendant l'analyse.
// La fusion (merge) se fait après la fin des threads, dans le thread appelant.
struct Stats {
  std::uint64_t lines = 0;
  std::uint64_t valid = 0;
  std::uint64_t invalid = 0;
  std::uint64_t saturated = 0;  // latences plafonnées
  std::array<std::uint64_t, 600> by_status{};
  std::unordered_map<std::int64_t, MinuteCount> minutes;
  UrlCounts urls;
  std::vector<std::uint32_t> latencies;  // µs, une par ligne valide
  std::uint64_t latency_sum_us = 0;

  void add(const Record& r);
  void count_invalid() noexcept;
  void merge(const Stats& other);
  // Forme canonique (latences triées) : rend `==` indépendant de l'ordre d'arrivée.
  void finalize();

  bool operator==(const Stats&) const = default;
};

}  // namespace logstat
