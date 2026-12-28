#include "textures_internal.hpp"

#include "cgpui/renderer/image_decode.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace cgpui::scene3d::gltf {
namespace {

constexpr std::uint32_t max_side = 2048;
constexpr std::size_t max_pixels = 4u * 1024 * 1024;
constexpr std::size_t max_entries = 16;
using Bytes = std::span<const std::uint8_t>;

const Json::Array& entries(const Json& root, std::string_view key) {
  const auto& table = root.at(key).array();
  if (table.empty()) invalid("empty image, sampler or texture array");
  if (table.size() > max_entries) too_large("too many images, samplers or textures");
  for (const auto& item : table)
    if (const auto* name = item.find("name")) (void)name->text();
  return table;
}

void validate_sampler(const Json& sampler) {
  sampler.keys({"magFilter", "minFilter", "wrapS", "wrapT", "name"});
  if (sampler.at("magFilter").index() != 9729 || sampler.at("minFilter").index() != 9729 ||
      sampler.at("wrapS").index() != 33071 || sampler.at("wrapT").index() != 33071)
    invalid("expected LINEAR filtering and CLAMP_TO_EDGE in both directions");
}

Bytes image_bytes(const Json& image, Bytes binary, std::span<BufferView> views) {
  image.keys({"bufferView", "mimeType", "name"});
  if (image.at("mimeType").text() != "image/png") invalid("expected an embedded PNG");
  const auto id = image.at("bufferView").index();
  if (id >= views.size()) invalid("image references a missing bufferView");
  auto& view = views[id];
  if (view.used || view.target || view.stride) invalid("image needs a dedicated packed bufferView");
  for (const auto& other : views) {
    if (&other != &view && other.start < view.start + view.length && view.start < other.start + other.length)
      invalid("image bufferView overlaps another bufferView");
  }
  view.used = true;
  return binary.subspan(view.start, view.length);
}

SceneTexture::Handle decode_texture(Bytes bytes, std::size_t& remaining, const std::stop_token& stop) {
  constexpr std::array<std::uint8_t, 16> header{
      137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 'I', 'H', 'D', 'R'};
  constexpr std::array<std::uint8_t, 12> end{
      0, 0, 0, 0, 'I', 'E', 'N', 'D', 174, 66, 96, 130};
  if (bytes.size() < 45 || !std::ranges::equal(bytes.first(header.size()), header) ||
      !std::ranges::equal(bytes.last(end.size()), end))
    invalid("expected complete PNG data in image bufferView");

  // The common decoder checks IHDR dimensions before allocating the bitmap.
  // A single decode is synchronous; discard the output if stopped during it.
  check_cancelled(stop);
  auto image = decode_image(bytes, {.max_width = max_side, .max_height = max_side,
      .max_pixels = remaining, .max_decoded_bytes = remaining * 4});
  check_cancelled(stop);
  if (image.status == ImageDecodeStatus::exceeds_limits) too_large("texture pixel budget exceeded");
  auto& bitmap = image.bitmap;
  if (!image.ready() || image.source_format != EncodedImageFormat::png ||
      bitmap.format != ImageFormat::rgba8_unorm || bitmap.stride != bitmap.width * 4)
    invalid("invalid glTF image");
  remaining -= std::size_t(bitmap.width) * bitmap.height;
  auto texture = SceneTexture::create(bitmap.width, bitmap.height, std::move(bitmap.pixels));
  check_cancelled(stop);
  if (!texture) throw texture.error();
  return std::move(*texture);
}

} // namespace

std::vector<SceneTexture::Handle> read_textures(const Json& root, Bytes binary,
                                                std::span<BufferView> views, const std::stop_token& stop) {
  if (!root.find("images") && !root.find("samplers") && !root.find("textures")) return {};
  const auto& images = entries(root, "images");
  const auto& samplers = entries(root, "samplers");
  const auto& textures = entries(root, "textures");
  for (const auto& sampler : samplers) validate_sampler(sampler);
  std::vector<bool> used(samplers.size());
  std::vector<SceneTexture::Handle> decoded(images.size()), result;
  std::size_t remaining = max_pixels;
  for (const auto& texture : textures) {
    texture.keys({"name", "sampler", "source"});
    const auto source = texture.at("source").index();
    const auto sampler = texture.at("sampler").index();
    if (source >= images.size() || sampler >= samplers.size()) invalid("missing image or sampler");
    used[sampler] = true;
    // Texture and material aliases share a single immutable image. Charge
    // decoded pixels per source, not per primitive or mesh.
    auto& handle = decoded[source];
    if (!handle) handle = decode_texture(image_bytes(images[source], binary, views), remaining, stop);
    result.push_back(handle);
  }
  if (std::ranges::find(used, false) != used.end() ||
      std::ranges::any_of(decoded, [](const auto& item) { return !item; }))
    invalid("unreferenced image or sampler");
  return result;
}

} // namespace cgpui::scene3d::gltf
