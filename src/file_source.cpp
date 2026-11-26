#include "file_source.hpp"

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <system_error>
#include <utility>

namespace logstat {
namespace {

std::string errno_message(const std::filesystem::path& p, const char* what) {
  return p.string() + " : " + what + " (" +
         std::error_code(errno, std::generic_category()).message() + ")";
}

// Ferme le descripteur à la sortie de portée.
class Fd {
 public:
  explicit Fd(int fd) noexcept : fd_(fd) {}
  Fd(const Fd&) = delete;
  Fd& operator=(const Fd&) = delete;
  ~Fd() {
    if (fd_ >= 0) ::close(fd_);
  }
  [[nodiscard]] int get() const noexcept { return fd_; }

 private:
  int fd_;
};

}  // namespace

std::expected<MappedFile, std::string> MappedFile::open(const std::filesystem::path& p) {
  const Fd fd(::open(p.c_str(), O_RDONLY | O_CLOEXEC));
  if (fd.get() < 0) return std::unexpected(errno_message(p, "ouverture impossible"));
  struct stat st{};
  if (::fstat(fd.get(), &st) != 0) return std::unexpected(errno_message(p, "fstat impossible"));
  if (!S_ISREG(st.st_mode)) return std::unexpected(p.string() + " : n'est pas un fichier régulier");
  if (st.st_size == 0) return MappedFile(nullptr, 0);  // mmap refuse une longueur nulle
  const auto size = static_cast<std::size_t>(st.st_size);
  void* addr = ::mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd.get(), 0);
  if (addr == MAP_FAILED) return std::unexpected(errno_message(p, "mmap impossible"));
  return MappedFile(addr, size);
}

MappedFile::MappedFile(MappedFile&& other) noexcept
    : addr_(std::exchange(other.addr_, nullptr)), size_(std::exchange(other.size_, 0)) {}

MappedFile& MappedFile::operator=(MappedFile&& other) noexcept {
  if (this != &other) {
    release();
    addr_ = std::exchange(other.addr_, nullptr);
    size_ = std::exchange(other.size_, 0);
  }
  return *this;
}

MappedFile::~MappedFile() { release(); }

void MappedFile::release() noexcept {
  if (addr_ != nullptr) ::munmap(addr_, size_);
  addr_ = nullptr;
  size_ = 0;
}

}  // namespace logstat
