#pragma once
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string_view>

namespace logstat {

inline constexpr std::size_t kMaxLineSize = std::size_t{64} * 1024;

enum class ParseError : std::uint8_t {
  TooLong,
  ControlChar,
  BadFormat,
  BadTimestamp,
  BadRequest,
  BadStatus,
  BadBytes,
  BadDuration,
};

// Enregistrement analysé. `url` pointe dans la ligne d'origine (pas de copie).
struct Record {
  std::string_view url;      // sans query string
  std::int64_t minute;       // minutes depuis 1970-01-01 00:00, date locale écrite dans le log
  std::uint32_t latency_us;  // saturé à UINT32_MAX
  std::uint16_t status;      // 100..599
  bool latency_saturated;
};

// Analyse UNE ligne (sans `\n` final). Pure, sans état, sans exception ni allocation.
[[nodiscard]] std::expected<Record, ParseError> parse_line(std::string_view line) noexcept;

}  // namespace logstat
