#include "cgpui/media/avi.hpp"
#include "reader_internal.hpp"

#include <fstream>

namespace cgpui::media::avi {
namespace {
bool local(const std::filesystem::path& path) {
#ifdef _WIN32
  const auto& name = path.native();
  return name.size() >= 3 && name[1] == L':' && name.find(L':', 2) == name.npos;
#else
  return !path.native().starts_with("//");
#endif
}

// Keep the file buffer and the decoder in one allocation. The borrowed
// LocalSource is used only while this object is alive, never by a destructor.
class LocalReader final : public Reader, private LocalSource {
 public:
  Result<void> open(const std::filesystem::path& file, std::stop_token stop, DecodeJpeg jpeg) {
    if (stop.stop_requested()) return std::unexpected(Error::cancelled);
    if (!buffer_.open(file, std::ios::binary | std::ios::in)) return std::unexpected(Error::io);
    const std::streamoff end = buffer_.pubseekoff(0, std::ios::end, std::ios::in);
    if (end < 0) return std::unexpected(Error::io);
    return Reader::open(*this, static_cast<Offset>(end), stop, jpeg);
  }

 private:
  Result<void> read(Offset at, std::span<Byte> bytes) override try {
    const auto offset = static_cast<std::streamoff>(at);
    const auto size = static_cast<std::streamsize>(bytes.size());
    // A short read can advance the underlying file position. Never reuse
    // the previous cursor after a partial read, failed seek or exception.
    const auto previous = cursor_;
    cursor_ = -1;
    if (previous != offset && buffer_.pubseekoff(offset, std::ios::beg, std::ios::in) == std::streampos(-1))
      return std::unexpected(Error::io);
    if (buffer_.sgetn(reinterpret_cast<char*>(bytes.data()), size) != size)
      return std::unexpected(Error::io);
    cursor_ = offset + size;
    return {};
  } catch (const std::ios_base::failure&) {
    return std::unexpected(Error::io);
  }

  std::filebuf buffer_;
  std::streamoff cursor_ = -1;
};
} // namespace

Result<Range> File::open(LocalSource& input, Offset end, std::stop_token stop) {
  local_ = &input;
  return root(end, stop);
}

Result<void> Reader::open(LocalSource& input, Offset end, std::stop_token stop, DecodeJpeg jpeg) {
  return initialize(file_.open(input, end, stop), stop, jpeg);
}

Result<std::unique_ptr<Decoder>> open_file(
    const std::filesystem::path& path, std::stop_token stop, DecodeJpeg jpeg) try {
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  if (path.empty() || path.native().contains(std::filesystem::path::value_type{}))
    return std::unexpected(Error::io);
  std::error_code ec;
  const auto absolute = std::filesystem::absolute(path, ec);
  if (ec || !local(absolute)) return std::unexpected(Error::io);
  const auto file = std::filesystem::canonical(absolute, ec);
  if (ec || !local(file) || !std::filesystem::is_regular_file(file, ec))
    return std::unexpected(Error::io);
  auto reader = std::make_unique<LocalReader>();
  const auto ready = reader->open(file, stop, jpeg);
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  if (!ready) return std::unexpected(ready.error());
  return reader;
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
} catch (const std::filesystem::filesystem_error&) {
  return std::unexpected(Error::io);
} catch (const std::ios_base::failure&) {
  return std::unexpected(Error::io);
}

} // namespace cgpui::media::avi

namespace cgpui::media {

Result<std::unique_ptr<Decoder>> open_avi(const std::filesystem::path& path, std::stop_token stop) {
  return avi::open_file(path, stop, nullptr);
}

} // namespace cgpui::media
