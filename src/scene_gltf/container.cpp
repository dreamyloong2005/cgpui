#include "document_internal.hpp"
#include "cancellation_internal.hpp"
#include "json_internal.hpp"

#include <new>

namespace cgpui::scene3d {

void gltf::check_cancelled(const std::stop_token& stop) {
  if (stop.stop_requested()) invalid("scene model load cancelled");
}

namespace {
using namespace gltf;
using Bytes = std::span<const std::uint8_t>;

std::uint32_t word(Bytes& input) {
  if (input.size() < 4) invalid("truncated GLB header");
  const auto value = std::uint32_t(input[0]) | (std::uint32_t(input[1]) << 8) |
                     (std::uint32_t(input[2]) << 16) | (std::uint32_t(input[3]) << 24);
  input = input.subspan(4);
  return value;
}

Bytes chunk(Bytes& input, std::uint32_t tag, std::size_t limit) {
  const auto length = word(input);
  if (word(input) != tag) invalid("expected GLB JSON then BIN chunks");
  if (!length || length % 4 || length > input.size()) invalid("invalid GLB chunk length");
  if (length > limit) too_large("GLB chunk exceeds budget");
  const auto bytes = input.first(length);
  input = input.subspan(length);
  return bytes;
}

Result<std::vector<Mesh>> decode(const std::stop_token& stop, auto&& read) {
  try {
    check_cancelled(stop);
    auto meshes = read();
    check_cancelled(stop);
    return meshes;
  } catch (const Error& error) {
    return std::unexpected(error);
  } catch (const std::bad_alloc&) {
    return std::unexpected(Error{ErrorCode::asset_too_large, "glTF allocation failed"});
  }
}
} // namespace

Result<std::vector<Mesh>> load_glb(std::span<const std::uint8_t> bytes, std::stop_token stop) {
  return decode(stop, [&] {
    const auto size = bytes.size();
    if (size > max_json_bytes + max_buffer_bytes + 28) too_large("GLB exceeds budget");
    if (word(bytes) != 0x46546c67 || word(bytes) != 2 || word(bytes) != size)
      invalid("invalid GLB magic, version or file length");
    const auto json = chunk(bytes, 0x4e4f534a, max_json_bytes);
    const auto bin = chunk(bytes, 0x004e4942, max_buffer_bytes);
    if (!bytes.empty()) invalid("unexpected additional GLB chunk");
    return document({reinterpret_cast<const char*>(json.data()), json.size()}, bin, {}, true, stop);
  });
}

Result<std::vector<Mesh>> load_gltf(std::string_view json, std::string_view buffer_name,
                                    std::span<const std::uint8_t> binary, std::stop_token stop) {
  return decode(stop, [&] { return document(json, binary, buffer_name, false, stop); });
}

} // namespace cgpui::scene3d
