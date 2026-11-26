#include "report.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <utility>

#include "timeutil.hpp"

namespace logstat {
namespace {

// µs -> "12.345" (millisecondes, 3 décimales) sans passer par les flottants.
std::string ms_string(std::uint64_t us) { return std::format("{}.{:03}", us / 1000, us % 1000); }

std::string mean_string(double mean_us) { return std::format("{:.3f}", mean_us / 1000.0); }

double error_rate(const MinuteRow& m) {
  return m.requests == 0 ? 0.0 : static_cast<double>(m.errors) / static_cast<double>(m.requests);
}

// Ajoute du texte formaté (chaîne de format vérifiée à la compilation).
template <typename... Args>
void put(std::string& out, std::format_string<Args...> fmt, Args&&... args) {
  std::format_to(std::back_inserter(out), fmt, std::forward<Args>(args)...);
}

// JSON : échappe ", \, les contrôles ; les octets >= 0x80 sont écrits \u00XX (octet par octet)
// pour toujours produire du JSON valide même si l'URL n'est pas de l'UTF-8 valide.
void json_string(std::string& out, std::string_view s) {
  out += '"';
  for (const char ch : s) {
    const auto u = static_cast<unsigned char>(ch);
    if (ch == '"') {
      out += "\\\"";
    } else if (ch == '\\') {
      out += "\\\\";
    } else if (u < 0x20 || u >= 0x7F) {
      std::format_to(std::back_inserter(out), "\\u{:04x}", u);
    } else {
      out += ch;
    }
  }
  out += '"';
}

}  // namespace

namespace {
// Rang (1..n) du percentile « nearest-rank » : ceil(p * n / 100).
std::size_t nearest_rank(std::size_t n, unsigned p) {
  return std::clamp<std::size_t>((static_cast<std::size_t>(p) * n + 99) / 100, 1, n);
}
}  // namespace

std::uint32_t percentile_nearest_rank(std::span<const std::uint32_t> sorted, unsigned p) {
  return sorted[nearest_rank(sorted.size(), p) - 1];
}

Summary summarize(Stats& stats, std::size_t top) {
  Summary s;
  s.lines = stats.lines;
  s.valid = stats.valid;
  s.invalid = stats.invalid;
  s.saturated = stats.saturated;

  for (std::size_t code = 0; code < stats.by_status.size(); ++code) {
    if (stats.by_status[code] > 0)
      s.by_status.emplace_back(static_cast<int>(code), stats.by_status[code]);
  }

  s.minutes.reserve(stats.minutes.size());
  for (const auto& [minute, c] : stats.minutes) s.minutes.push_back({minute, c.requests, c.errors});
  std::ranges::sort(s.minutes, {}, &MinuteRow::minute);

  std::vector<const UrlCounts::value_type*> entries;
  entries.reserve(stats.urls.size());
  for (const auto& kv : stats.urls) entries.push_back(&kv);
  const auto by_count_then_url = [](const auto* a, const auto* b) {
    return a->second != b->second ? a->second > b->second : a->first < b->first;
  };
  const std::size_t k = std::min(top, entries.size());
  std::partial_sort(entries.begin(), entries.begin() + static_cast<std::ptrdiff_t>(k),
                    entries.end(), by_count_then_url);
  for (std::size_t i = 0; i < k; ++i) s.top_urls.push_back({entries[i]->first, entries[i]->second});

  if (!stats.latencies.empty()) {
    stats.finalize();
    const std::span<const std::uint32_t> lat = stats.latencies;
    s.latency =
        LatencySummary{static_cast<double>(stats.latency_sum_us) / static_cast<double>(lat.size()),
                       percentile_nearest_rank(lat, 50), percentile_nearest_rank(lat, 95),
                       percentile_nearest_rank(lat, 99), lat.back()};
  }
  return s;
}

std::string format_minute(std::int64_t minute) {
  std::int64_t days = minute / 1440;
  std::int64_t rem = minute % 1440;
  if (rem < 0) {
    rem += 1440;
    --days;
  }
  const Civil c = civil_from_days(days);
  return std::format("{:04}-{:02}-{:02} {:02}:{:02}", c.year, c.month, c.day, rem / 60, rem % 60);
}

std::string format_text(const Summary& s) {
  std::string out;
  put(out, "Lignes : {} (valides : {}, invalides : {})\n", s.lines, s.valid, s.invalid);
  if (s.saturated > 0) put(out, "Latences plafonnées : {}\n", s.saturated);

  put(out, "\nCodes HTTP :\n");
  for (const auto& [code, count] : s.by_status) put(out, "  {}  {:>10}\n", code, count);

  put(out, "\nTaux d'erreur par minute (statut >= 500) :\n");
  for (const MinuteRow& m : s.minutes) {
    put(out, "  {}  requêtes {:>8}  erreurs {:>6}  taux {:>6.2f} %\n", format_minute(m.minute),
        m.requests, m.errors, error_rate(m) * 100.0);
  }

  put(out, "\nTop {} des URL :\n", s.top_urls.size());
  for (const UrlRow& u : s.top_urls) put(out, "  {:>10}  {}\n", u.count, u.url);

  if (s.latency) {
    put(out, "\nLatence (ms) : moyenne {}  p50 {}  p95 {}  p99 {}  max {}\n",
        mean_string(s.latency->mean_us), ms_string(s.latency->p50_us), ms_string(s.latency->p95_us),
        ms_string(s.latency->p99_us), ms_string(s.latency->max_us));
  } else {
    put(out, "\nLatence : n/a\n");
  }
  return out;
}

std::string format_json(const Summary& s) {
  std::string out;
  put(out,
      "{{\n  \"lines\": {},\n  \"valid\": {},\n  \"invalid\": {},\n  \"latency_saturated\": {},\n",
      s.lines, s.valid, s.invalid, s.saturated);

  put(out, "  \"status\": {{");
  for (std::size_t i = 0; i < s.by_status.size(); ++i) {
    put(out, "{}\"{}\": {}", i == 0 ? "" : ", ", s.by_status[i].first, s.by_status[i].second);
  }
  put(out, "}},\n  \"minutes\": [");
  for (std::size_t i = 0; i < s.minutes.size(); ++i) {
    const MinuteRow& m = s.minutes[i];
    put(out,
        "{}\n    {{\"minute\": \"{}\", \"requests\": {}, \"errors\": {}, \"error_rate\": {:.4f}}}",
        i == 0 ? "" : ",", format_minute(m.minute), m.requests, m.errors, error_rate(m));
  }
  put(out, "{}],\n  \"top_urls\": [", s.minutes.empty() ? "" : "\n  ");
  for (std::size_t i = 0; i < s.top_urls.size(); ++i) {
    put(out, "{}\n    {{\"url\": ", i == 0 ? "" : ",");
    json_string(out, s.top_urls[i].url);
    put(out, ", \"count\": {}}}", s.top_urls[i].count);
  }
  put(out, "{}],\n  \"latency_ms\": ", s.top_urls.empty() ? "" : "\n  ");
  if (s.latency) {
    put(out, "{{\"mean\": {}, \"p50\": {}, \"p95\": {}, \"p99\": {}, \"max\": {}}}\n}}\n",
        mean_string(s.latency->mean_us), ms_string(s.latency->p50_us), ms_string(s.latency->p95_us),
        ms_string(s.latency->p99_us), ms_string(s.latency->max_us));
  } else {
    put(out, "null\n}}\n");
  }
  return out;
}

}  // namespace logstat
