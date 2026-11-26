#pragma once
#include <expected>
#include <filesystem>
#include <string>
#include <string_view>

namespace logstat {

// Fichier régulier mappé en lecture seule (RAII). Un fichier tronqué pendant la lecture
// peut provoquer SIGBUS (limite connue de mmap, voir docs/DECISIONS.md D-03).
class MappedFile {
 public:
  [[nodiscard]] static std::expected<MappedFile, std::string> open(const std::filesystem::path& p);

  MappedFile(const MappedFile&) = delete;
  MappedFile& operator=(const MappedFile&) = delete;
  MappedFile(MappedFile&& other) noexcept;
  MappedFile& operator=(MappedFile&& other) noexcept;
  ~MappedFile();

  // Contenu du fichier ; vide pour un fichier vide.
  [[nodiscard]] std::string_view view() const noexcept {
    return {static_cast<const char*>(addr_), size_};
  }

 private:
  MappedFile(void* addr, std::size_t size) noexcept : addr_(addr), size_(size) {}
  void release() noexcept;

  void* addr_ = nullptr;
  std::size_t size_ = 0;
};

}  // namespace logstat
