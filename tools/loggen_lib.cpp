#include "loggen_lib.hpp"

#include <format>
#include <iterator>
#include <ostream>
#include <sstream>

#include "timeutil.hpp"

namespace logstat::tools {
namespace {

// PRNG SplitMix64 : algorithme fixe et portable (les distributions de <random> ne le sont pas).
class Rng {
 public:
  explicit Rng(std::uint64_t seed) noexcept : state_(seed) {}
  std::uint64_t next() noexcept {
    state_ += 0x9E3779B97F4A7C15ULL;
    std::uint64_t z = state_;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
  }
  std::uint64_t below(std::uint64_t n) noexcept { return next() % n; }

 private:
  std::uint64_t state_;
};

constexpr std::uint64_t kUrlKinds = 200;

struct StatusWeight {
  int code;
  unsigned weight;
};
constexpr StatusWeight kStatuses[] = {{200, 70}, {304, 8}, {301, 4}, {404, 7}, {400, 2},
                                      {403, 2},  {500, 3}, {502, 2}, {503, 2}};

int pick_status(Rng& rng) {
  unsigned r = static_cast<unsigned>(rng.below(100));
  for (const auto& s : kStatuses) {
    if (r < s.weight) return s.code;
    r -= s.weight;
  }
  return 200;
}

void append_url(std::string& out, Rng& rng) {
  // Distribution biaisée vers les petits indices (quelques URL très populaires).
  const std::uint64_t idx = rng.below(kUrlKinds) * rng.below(kUrlKinds) / kUrlKinds;
  switch (idx % 4) {
    case 0:
      std::format_to(std::back_inserter(out), "/api/items/{}", idx);
      break;
    case 1:
      std::format_to(std::back_inserter(out), "/static/img{}.png", idx);
      break;
    case 2:
      std::format_to(std::back_inserter(out), "/page/{}", idx);
      break;
    default:
      std::format_to(std::back_inserter(out), "/search?q=term{}", rng.below(50));
      break;
  }
}

std::string_view pick_method(Rng& rng) {
  const auto r = rng.below(100);
  if (r < 85) return "GET";
  if (r < 95) return "POST";
  if (r < 98) return "PUT";
  return "DELETE";
}

void append_invalid(std::string& out, Rng& rng, const std::string& valid_line) {
  switch (rng.below(5)) {
    case 0:
      out += "this is not a log line";
      break;
    case 1:
      out.append(valid_line, 0, 10 + rng.below(30));
      break;  // ligne tronquée
    case 2:
      break;  // ligne vide
    case 3:
      out += "192.0.2.1 - - [26/Nov/2026:00:00:00 +0000] \"GET /x HTTP/1.1\" 999 0 0.001";
      break;
    default:
      out += "192.0.2.1 - - [26/Nov/2026:00:00:00 +0000] \"GET /x HTTP/1.1\" 200 0 abc";
      break;
  }
}

}  // namespace

void generate_log(std::ostream& out, std::uint64_t lines, std::uint64_t seed) {
  Rng rng(seed);
  constexpr std::int64_t kStartDay = days_from_civil(2026, 11, 26);
  std::int64_t second =
      kStartDay * 86400;  // l'horloge avance en moyenne d'1 s toutes les 20 lignes
  std::string buf;
  std::string line;
  for (std::uint64_t i = 0; i < lines; ++i) {
    if (rng.below(20) == 0) ++second;
    const std::int64_t day = second / 86400;
    const std::int64_t sod = second % 86400;
    const Civil c = civil_from_days(day);

    line.clear();
    const int status = pick_status(rng);
    const std::uint64_t bytes = status == 304 ? 0 : 200 + rng.below(50000);
    std::uint64_t ms = 1 + rng.below(100) * rng.below(100) / 40;  // 1..250 ms
    if (rng.below(50) == 0) ms += 500 + rng.below(4000);          // 2 % de requêtes lentes
    std::format_to(std::back_inserter(line),
                   "192.0.2.{} - - [{:02}/{}/{:04}:{:02}:{:02}:{:02} +0000] \"{} ",
                   1 + rng.below(254), c.day, kMonths[c.month - 1], c.year, sod / 3600,
                   sod % 3600 / 60, sod % 60, pick_method(rng));
    append_url(line, rng);
    std::format_to(std::back_inserter(line), " HTTP/1.1\" {} {} {}.{:03}", status, bytes, ms / 1000,
                   ms % 1000);

    if (rng.below(1000) == 0) {
      append_invalid(buf, rng, line);
    } else {
      buf += line;
    }
    buf += '\n';
    if (buf.size() >= (1U << 20)) {
      out.write(buf.data(), static_cast<std::streamsize>(buf.size()));
      buf.clear();
    }
  }
  out.write(buf.data(), static_cast<std::streamsize>(buf.size()));
}

std::string generate_log_string(std::uint64_t lines, std::uint64_t seed) {
  std::ostringstream os;
  generate_log(os, lines, seed);
  return std::move(os).str();
}

}  // namespace logstat::tools
