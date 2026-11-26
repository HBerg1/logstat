#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "stats.hpp"

namespace logstat {

struct MinuteRow {
  std::int64_t minute;
  std::uint64_t requests;
  std::uint64_t errors;
  bool operator==(const MinuteRow&) const = default;
};

struct UrlRow {
  std::string url;
  std::uint64_t count;
  bool operator==(const UrlRow&) const = default;
};

struct LatencySummary {
  double mean_us;
  std::uint32_t p50_us;
  std::uint32_t p95_us;
  std::uint32_t p99_us;
  std::uint32_t max_us;
  bool operator==(const LatencySummary&) const = default;
};

struct Summary {
  std::uint64_t lines = 0;
  std::uint64_t valid = 0;
  std::uint64_t invalid = 0;
  std::uint64_t saturated = 0;
  std::vector<std::pair<int, std::uint64_t>> by_status;  // triés par code
  std::vector<MinuteRow> minutes;                        // triées par minute
  std::vector<UrlRow> top_urls;                          // tri : compte décroissant, url croissante
  std::optional<LatencySummary> latency;                 // absent si aucune ligne valide
  bool operator==(const Summary&) const = default;
};

// Percentile « nearest-rank » : valeur de rang ceil(p/100 * n). `sorted` trié, non vide, 1 <= p <=
// 100.
[[nodiscard]] std::uint32_t percentile_nearest_rank(std::span<const std::uint32_t> sorted,
                                                    unsigned p);

// Réordonne les latences de `stats` sur place (sélection des percentiles) : référence non const.
[[nodiscard]] Summary summarize(Stats& stats, std::size_t top);

[[nodiscard]] std::string format_minute(std::int64_t minute);  // "2026-11-26 14:03"
[[nodiscard]] std::string format_text(const Summary& s);
[[nodiscard]] std::string format_json(const Summary& s);

}  // namespace logstat
