#pragma once
#include <cstdint>
#include <iosfwd>
#include <string>

namespace logstat::tools {

// Génère `lines` lignes de log synthétiques, reproductibles (même graine = mêmes octets).
// IP dans 192.0.2.0/24 (RFC 5737, documentation) : jamais de vraies adresses.
// Environ 0,1 % de lignes volontairement invalides.
void generate_log(std::ostream& out, std::uint64_t lines, std::uint64_t seed);
[[nodiscard]] std::string generate_log_string(std::uint64_t lines, std::uint64_t seed);

}  // namespace logstat::tools
