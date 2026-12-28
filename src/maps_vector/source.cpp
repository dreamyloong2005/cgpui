#include "style_internal.hpp"
#include "cgpui/core/utf8.hpp"

#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <utility>

namespace cgpui::maps {
namespace fs = std::filesystem;

VectorSource::VectorSource(fs::path root, std::string attribution, VectorStyle style)
    : credit_(std::move(attribution)), style_(std::move(style)) {
  if (root.empty() || !utf8::single_line(credit_) || credit_.find_first_not_of(' ') == std::string::npos)
    throw std::invalid_argument("Missing MVT root or attribution");
  if (!mvt::valid_style(style_)) throw std::invalid_argument("Invalid vector style");
  root_ = fs::absolute(root);
}

std::string VectorSource::attribution() const { return credit_; }

std::expected<DecodedImageBitmap, std::string>
VectorSource::load(TileId id, std::stop_token stop) const {
  if (stop.stop_requested()) return std::unexpected("cancelled");
  if (!id.valid()) return std::unexpected("invalid XYZ address");
  const auto file = root_ / std::to_string(id.z) / std::to_string(id.x) / (std::to_string(id.y) + ".mvt");
  std::error_code error;
  if (!fs::is_regular_file(file, error)) return std::unexpected("missing MVT");
  const auto size = fs::file_size(file, error);
  if (error) return std::unexpected("cannot stat MVT");
  if (size > mvt::max_bytes) return std::unexpected("MVT exceeds 1 MiB");

  std::ifstream input(file, std::ios::binary);
  if (!input) return std::unexpected("cannot open MVT");
  std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
  std::span remaining(bytes);
  while (!remaining.empty()) {
    if (stop.stop_requested()) return std::unexpected("cancelled");
    const auto n = std::min<std::size_t>(remaining.size(), 32 * 1024);
    if (!input.read(reinterpret_cast<char*>(remaining.data()), static_cast<std::streamsize>(n)))
      return std::unexpected("truncated MVT");
    remaining = remaining.subspan(n);
  }
  if (input.peek() != std::char_traits<char>::eof() || input.bad()) return std::unexpected("cannot read MVT");
  return render_vector_tile(id, bytes, style_, stop);
}

} // namespace cgpui::maps
