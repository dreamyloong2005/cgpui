#pragma once

#include "row_stream.hpp"
#include "writer_state.hpp"
#include "cgpui/renderer/text/text_measurement.hpp"

#include <new>
#include <stdexcept>
#include <utility>

namespace lab::paint_stream {

struct RowCounts {
  std::size_t solids = 0, texts = 0, images = 0;
};

// A controlled workload, not an adapter for arbitrary PaintList callbacks.
// No image uploads or invalidations here: the renderer owns resident assets.
class RowWriter final : public WriterState {
 public:
  template<class Paint>
  [[nodiscard]] static std::optional<RowStream> record(
      std::size_t max_inline_bytes, Paint&& paint, RowCounts hint = {}) {
    try {
      RowWriter writer(max_inline_bytes);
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
  void fill_measured_text(cgpui::Rect bounds, cgpui::Color color, const cgpui::TextMeasurement& measurement);
  void draw_image(cgpui::Rect bounds, cgpui::ImageAssetDescriptor asset,
                  std::optional<cgpui::Rect> source_rect = {}, std::optional<cgpui::Color> tint = {},
                  cgpui::ImageSamplingMode sampling = cgpui::ImageSamplingMode::linear);

 private:
  using WriterState::WriterState;
  using Kind = RowStream::Kind;
  bool prepare(std::size_t bytes, RowCounts hint);
  RowStream stream_;
};

} // namespace lab::paint_stream
