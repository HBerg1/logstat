#include "line_parser.hpp"

#include <limits>

#include "timeutil.hpp"

namespace logstat {
namespace {

constexpr bool is_digit(char c) noexcept { return c >= '0' && c <= '9'; }

// Curseur sur une vue : consomme le début de la ligne.
class Cursor {
 public:
  explicit Cursor(std::string_view s) noexcept : s_(s) {}

  [[nodiscard]] bool empty() const noexcept { return s_.empty(); }
  [[nodiscard]] std::string_view rest() const noexcept { return s_; }
  void advance(std::size_t n) noexcept { s_.remove_prefix(n); }

  bool eat(char c) noexcept {
    if (s_.empty() || s_.front() != c) return false;
    s_.remove_prefix(1);
    return true;
  }
  bool eat(std::string_view literal) noexcept {
    if (!s_.starts_with(literal)) return false;
    s_.remove_prefix(literal.size());
    return true;
  }
  // Jeton non vide jusqu'à `delim` (non consommé) ; vue vide si absent.
  std::string_view token_until(char delim) noexcept {
    const std::size_t p = s_.find(delim);
    if (p == std::string_view::npos || p == 0) return {};
    const std::string_view t = s_.substr(0, p);
    s_.remove_prefix(p);
    return t;
  }
  // Exactement `count` chiffres.
  bool read_digits(std::size_t count, unsigned& out) noexcept {
    if (s_.size() < count) return false;
    unsigned v = 0;
    for (std::size_t i = 0; i < count; ++i) {
      if (!is_digit(s_[i])) return false;
      v = v * 10 + static_cast<unsigned>(s_[i] - '0');
    }
    out = v;
    s_.remove_prefix(count);
    return true;
  }
  // Plus longue suite de chiffres (peut être vide).
  std::string_view take_digits() noexcept {
    std::size_t n = 0;
    while (n < s_.size() && is_digit(s_[n])) ++n;
    const std::string_view t = s_.substr(0, n);
    s_.remove_prefix(n);
    return t;
  }

 private:
  std::string_view s_;
};

unsigned month_number(std::string_view name) noexcept {
  for (unsigned i = 0; i < kMonths.size(); ++i) {
    if (kMonths[i] == name) return i + 1;
  }
  return 0;
}

// "26/Nov/2026:14:03:07 +0000]" (le '[' est déjà consommé).
bool parse_timestamp(Cursor& c, std::int64_t& minute) noexcept {
  unsigned day = 0;
  unsigned year = 0;
  unsigned hour = 0;
  unsigned min = 0;
  unsigned sec = 0;
  unsigned tz = 0;
  if (!c.read_digits(2, day) || !c.eat('/')) return false;
  if (c.rest().size() < 3) return false;
  const unsigned month = month_number(c.rest().substr(0, 3));
  if (month == 0) return false;
  c.advance(3);
  if (!c.eat('/') || !c.read_digits(4, year) || !c.eat(':') || !c.read_digits(2, hour) ||
      !c.eat(':') || !c.read_digits(2, min) || !c.eat(':') || !c.read_digits(2, sec) ||
      !c.eat(' ')) {
    return false;
  }
  if (!(c.eat('+') || c.eat('-')) || !c.read_digits(4, tz) || !c.eat(']')) return false;
  if (year < 1 || day < 1 || day > days_in_month(year, month) || hour > 23 || min > 59 ||
      sec > 60) {
    return false;
  }
  minute = days_from_civil(year, month, day) * 1440 + static_cast<std::int64_t>(hour) * 60 +
           static_cast<std::int64_t>(min);
  return true;
}

// Durée en secondes "12" ou "0.042" -> microsecondes (arrondi), saturée à UINT32_MAX.
bool parse_duration(Cursor& c, std::uint32_t& us, bool& saturated) noexcept {
  const std::string_view whole_digits = c.take_digits();
  if (whole_digits.empty()) return false;
  std::uint64_t whole = 0;
  bool sat = false;
  for (const char d : whole_digits) {
    whole = whole * 10 + static_cast<std::uint64_t>(d - '0');
    if (whole >
        4294) {  // 4294 s * 1e6 dépasse presque UINT32_MAX : on borne pour éviter l'overflow
      sat = true;
      whole = 4294;
    }
  }
  std::uint64_t micro = 0;
  if (c.eat('.')) {
    const std::string_view frac = c.take_digits();
    if (frac.empty()) return false;
    std::uint64_t scale = 100000;
    for (std::size_t i = 0; i < frac.size() && i < 6; ++i) {
      micro += static_cast<std::uint64_t>(frac[i] - '0') * scale;
      scale /= 10;
    }
    if (frac.size() > 6 && frac[6] >= '5') ++micro;  // arrondi au µs
  }
  std::uint64_t total = whole * 1000000 + micro;
  constexpr std::uint64_t kMax = std::numeric_limits<std::uint32_t>::max();
  if (sat || total > kMax) {
    total = kMax;
    sat = true;
  }
  us = static_cast<std::uint32_t>(total);
  saturated = sat;
  return true;
}

constexpr bool is_upper_word(std::string_view s) noexcept {
  if (s.empty()) return false;
  for (const char ch : s) {
    if (ch < 'A' || ch > 'Z') return false;
  }
  return true;
}

}  // namespace

std::expected<Record, ParseError> parse_line(std::string_view line) noexcept {
  using std::unexpected;
  if (line.size() > kMaxLineSize) return unexpected(ParseError::TooLong);
  for (const char ch : line) {
    const auto u = static_cast<unsigned char>(ch);
    if (u < 0x20 || u == 0x7F) return unexpected(ParseError::ControlChar);
  }

  Cursor c(line);
  // <ip> <ident> <user> [
  for (int i = 0; i < 3; ++i) {
    if (c.token_until(' ').empty() || !c.eat(' ')) return unexpected(ParseError::BadFormat);
  }
  if (!c.eat('[')) return unexpected(ParseError::BadFormat);

  Record rec{};
  if (!parse_timestamp(c, rec.minute)) return unexpected(ParseError::BadTimestamp);

  // "METHOD url proto"
  if (!c.eat(" \"")) return unexpected(ParseError::BadFormat);
  const std::string_view method = c.token_until(' ');
  if (!is_upper_word(method) || !c.eat(' ')) return unexpected(ParseError::BadRequest);
  std::string_view url = c.token_until(' ');
  if (url.empty() || !c.eat(' ')) return unexpected(ParseError::BadRequest);
  const std::string_view proto = c.token_until('"');
  if (proto.empty() || proto.find(' ') != std::string_view::npos || !c.eat('"')) {
    return unexpected(ParseError::BadRequest);
  }
  url = url.substr(0, url.find('?'));
  if (url.empty()) return unexpected(ParseError::BadRequest);
  rec.url = url;

  // statut
  unsigned status = 0;
  if (!c.eat(' ') || !c.read_digits(3, status) || status < 100 || status > 599 || !c.eat(' ')) {
    return unexpected(ParseError::BadStatus);
  }
  rec.status = static_cast<std::uint16_t>(status);

  // octets : entier ou '-'
  if (!c.eat('-') && c.take_digits().empty()) return unexpected(ParseError::BadBytes);
  if (!c.eat(' ')) return unexpected(ParseError::BadBytes);

  // durée, dernier champ
  if (!parse_duration(c, rec.latency_us, rec.latency_saturated) || !c.empty()) {
    return unexpected(ParseError::BadDuration);
  }
  return rec;
}

}  // namespace logstat
