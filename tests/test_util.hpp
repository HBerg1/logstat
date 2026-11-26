#pragma once
#include <unistd.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

#include "stats.hpp"

// Fichier temporaire supprimé à la destruction. `name` doit être unique par test.
class TempFile {
 public:
  TempFile(std::string_view name, std::string_view content)
      : path_(std::filesystem::temp_directory_path() /
              ("logstat-test-" + std::to_string(::getpid()) + "-" + std::string(name))) {
    std::ofstream f(path_, std::ios::binary);
    f.write(content.data(), static_cast<std::streamsize>(content.size()));
  }
  TempFile(const TempFile&) = delete;
  TempFile& operator=(const TempFile&) = delete;
  ~TempFile() {
    std::error_code ec;
    std::filesystem::remove(path_, ec);
  }
  [[nodiscard]] const std::filesystem::path& path() const { return path_; }

 private:
  std::filesystem::path path_;
};

inline constexpr std::string_view kGoodLine =
    R"(192.0.2.17 - - [26/Nov/2026:14:03:07 +0000] "GET /api/items?id=42 HTTP/1.1" 200 5123 0.042)";

// Forme canonique (latences triées) pour comparer deux résultats avec ==.
inline logstat::Stats canon(logstat::Stats s) {
  s.finalize();
  return s;
}
