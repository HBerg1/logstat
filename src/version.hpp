#pragma once
#include <string_view>

namespace logstat {
// Squelette : remplacé par les vrais modules à l'étape C.
[[nodiscard]] std::string_view version() noexcept;
}  // namespace logstat
