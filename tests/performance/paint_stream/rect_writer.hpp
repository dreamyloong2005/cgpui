#pragma once

#include "rect_stream.hpp"
#include "writer_state.hpp"

#include <new>
#include <stdexcept>
#include <utility>

namespace lab::paint_stream {

struct RectCounts {
  std::size_t solids = 0;
  std::size_t rounded = 0;
};

// A single pass for pure rectangle scenes. No pre-scan, implicit conversion
// of other primitives, or re-execution of the callback on failure.
class RectWriter final : public WriterState {
 public:
  template<class Paint>
  [[nodiscard]] static std::optional<RectStream> record(
      std::size_t max_inline_bytes, Paint&& paint, RectCounts hint = {}) {
    try {
      RectWriter writer(max_inline_bytes);
      if (!writer.prepare(max_inline_bytes, hint)) return std::nullopt;
      std::forward<Paint>(paint)(writer);
      if (!writer.valid_) return std::nullopt;
      return std::move(writer.stream_);
    } catch (const std::bad_alloc&) {
      return std::nullopt;
    } catch (const std::length_error&) {
      return std::nullopt;
    }
  }

  void fill_rect(cgpui::Rect rect, cgpui::Color color);
  void fill_rounded_rect(cgpui::Rect rect, cgpui::Color color, cgpui::BorderRadii radius);
  void fill_stroked_rounded_rect(cgpui::Rect rect, cgpui::Color color, cgpui::BorderRadii radius,
                                 cgpui::Color border, float width);
  void stroke_rounded_rect(cgpui::Rect rect, cgpui::Color border, cgpui::BorderRadii radius, float width);

 private:
  using WriterState::WriterState;
  bool prepare(std::size_t bytes, RectCounts hint);
  void rounded(cgpui::Rect rect, cgpui::Color color, cgpui::BorderRadii radius,
               bool fill, std::optional<cgpui::Color> border, float width);
  RectStream stream_;
};

} // namespace lab::paint_stream
