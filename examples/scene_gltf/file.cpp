#include "viewer.hpp"
#include "cgpui/scene3d/gltf.hpp"

#include <algorithm>
#include <fstream>

namespace lab::model {
namespace {
using namespace cgpui;

Result<std::vector<std::uint8_t>> read_bytes(const std::filesystem::path& path, std::size_t limit,
                                            std::stop_token stop) {
  const Error cancelled{ErrorCode::asset_io_failed, "Load cancelled"};
  if (stop.stop_requested()) return std::unexpected(cancelled);
  std::error_code ec;
  if (!std::filesystem::is_regular_file(path, ec))
    return std::unexpected(Error{ErrorCode::asset_io_failed, "expected a local regular file"});
  const auto length = std::filesystem::file_size(path, ec);
  if (ec || !length) return std::unexpected(Error{ErrorCode::asset_io_failed, "empty or unreadable file"});
  if (length > limit) return std::unexpected(Error{ErrorCode::asset_too_large, "model file exceeds limit"});
  std::ifstream stream(path, std::ios::binary);
  std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
  for (std::size_t pos = 0; pos < bytes.size();) {
    if (stop.stop_requested()) return std::unexpected(cancelled);
    const auto n = std::min<std::size_t>(64 * 1024, bytes.size() - pos);
    if (!stream.read(reinterpret_cast<char*>(bytes.data() + pos), static_cast<std::streamsize>(n)))
      return std::unexpected(Error{ErrorCode::asset_io_failed, "model file read failed"});
    pos += n;
  }
  if (stream.peek() != std::char_traits<char>::eof() || stream.bad())
    return std::unexpected(Error{ErrorCode::asset_io_failed, "model file read failed or size changed"});
  return bytes;
}
} // namespace

cgpui::Result<Meshes> read_model(const std::filesystem::path& path, const std::filesystem::path& binary,
                                std::stop_token stop) {
  constexpr auto mib = 1024u * 1024;
  auto bytes = read_bytes(path, binary.empty() ? 18 * mib + 28 : 2 * mib, stop);
  if (!bytes) return std::unexpected(bytes.error());
  if (binary.empty()) return cgpui::scene3d::load_glb(*bytes, stop);
  // Open the two explicit user paths only, never a URI from the document.
  auto bin = read_bytes(binary, 16 * mib, stop);
  if (!bin) return std::unexpected(bin.error());
  const auto name = binary.filename().u8string();
  return cgpui::scene3d::load_gltf(
      {reinterpret_cast<const char*>(bytes->data()), bytes->size()},
      {reinterpret_cast<const char*>(name.data()), name.size()}, *bin, stop);
}

} // namespace lab::model
