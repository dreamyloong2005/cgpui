#pragma once

#include "cgpui/renderer/renderer_commands.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cgpui { class RenderFrame; }

namespace lab::paint_stream {

// Draws only. Each tag consumes the next item in its column, so even
// transparent overlaps retain their original order without a per-item index.
class RowStream final {
 public:
  [[nodiscard]] std::size_t size() const;
  [[nodiscard]] std::size_t inline_bytes() const;
  void replay(cgpui::RenderFrame& frame) const;

 private:
  friend class RowWriter;
  enum class Kind : std::uint8_t { solid, text, image };
  std::vector<Kind> order_;
  std::vector<cgpui::SolidRect> solids_;
  std::vector<cgpui::TextDraw> texts_;
  std::vector<cgpui::ImageDraw> images_;
};

} // namespace lab::paint_stream
