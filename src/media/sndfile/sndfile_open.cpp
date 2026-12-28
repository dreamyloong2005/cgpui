#include "sndfile_internal.hpp"

#ifdef CGPUI_HAS_SNDFILE_HEADER
#include <bit>
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace cgpui::media::sndfile {

Reader::~Reader() {
  if (file_) close_(file_);
  if (fd_ >= 0) ::close(fd_);
  if (library_) dlclose(library_);
}

bool Reader::load() {
  library_ = dlopen("libsndfile.so.1", RTLD_NOW | RTLD_LOCAL);
  if (!library_) return false;
  const auto resolve = [this]<class Fn>(Fn& slot, const char* symbol) {
    slot = std::bit_cast<Fn>(dlsym(library_, symbol));
    return slot != nullptr;
  };
  return resolve(open_fd_, "sf_open_fd") && resolve(close_, "sf_close") &&
         resolve(seek_, "sf_seek") && resolve(error_, "sf_error") &&
         resolve(read_short_, "sf_readf_short") && resolve(read_float_, "sf_readf_float");
}

Result<void> Reader::start(const std::filesystem::path& path, std::stop_token stop) {
  if (!load()) return std::unexpected(Error::unavailable);
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  const auto& name = path.native();
  std::error_code ec;
  if (name.empty() || name.contains('\0') || name.contains("://") || name.starts_with("//") ||
      !std::filesystem::is_regular_file(path, ec)) return std::unexpected(Error::io);
  // Recheck the opened descriptor, not only the path. Don't let replacement
  // with a FIFO block the worker or give the codec a name to reopen.
  fd_ = ::open(path.c_str(), O_RDONLY | O_NONBLOCK | O_NOCTTY | O_CLOEXEC | O_NOFOLLOW);
  struct stat st{};
  if (fd_ < 0 || fstat(fd_, &st) < 0 || !S_ISREG(st.st_mode)) return std::unexpected(Error::io);
  if (st.st_size <= 0) return std::unexpected(Error::corrupt);
  if (st.st_size > 8LL * 1024 * 1024 * 1024) return std::unexpected(Error::limit);
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  SF_INFO info{};
  file_ = open_fd_(fd_, SFM_READ, &info, SF_FALSE);
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  // sf_error(nullptr) after a failed open is global, not per reader.
  if (!file_) return std::unexpected(Error::unsupported);
  if (!info.seekable || info.sections != 1 || info.frames <= 0 || info.channels < 1 ||
      info.channels > 2 || info.samplerate < 8000 || info.samplerate > 192000)
    return std::unexpected(Error::unsupported);
  if (info.frames > 7LL * 24 * 3600 * info.samplerate) return std::unexpected(Error::limit);
  frames_ = info.frames;
  format_.sample_rate = static_cast<std::uint32_t>(info.samplerate);
  format_.channels = static_cast<std::uint32_t>(info.channels);
  format_.duration = Time(frames_ * 1'000'000 / info.samplerate);
  const auto encoding = info.format & SF_FORMAT_SUBMASK;
  floating_ = encoding == SF_FORMAT_FLOAT || encoding == SF_FORMAT_DOUBLE;
  return {};
}

} // namespace cgpui::media::sndfile
#endif

namespace cgpui::media {

Result<std::unique_ptr<Decoder>> open_sndfile(const std::filesystem::path& path, std::stop_token stop) try {
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
#ifdef CGPUI_HAS_SNDFILE_HEADER
  auto reader = std::make_unique<sndfile::Reader>();
  const auto ready = reader->start(path, stop);
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  if (!ready) return std::unexpected(ready.error());
  return reader;
#else
  (void)path;
  return std::unexpected(Error::unavailable);
#endif
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

} // namespace cgpui::media
