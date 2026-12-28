#pragma once

#include "cgpui/ui/paint.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace lab::paint_stream {

// Test-only snapshot of the draw portion of one frame, in logical pixels.
// The budget counts the index and typed values, not nested stack allocations.
class RectStream final {
 public:
  [[nodiscard]] static std::optional<RectStream> pack(
      const cgpui::PaintList& list, std::size_t max_inline_bytes);
  [[nodiscard]] std::size_t size() const;
  [[nodiscard]] std::size_t inline_bytes() const;
  void replay(cgpui::RenderFrame& frame) const;

 private:
  friend class RectWriter;
  class Recorder;
  static constexpr std::uint32_t rounded_tag = std::uint32_t{1} << 31;
  void append(cgpui::SolidRect rect);
  void append(cgpui::RoundedRectDraw rect);
  std::vector<std::uint32_t> order_;
  std::vector<cgpui::SolidRect> solids_;
  std::vector<cgpui::RoundedRectDraw> rounded_;
};

} // namespace lab::paint_stream
