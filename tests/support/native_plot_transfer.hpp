#pragma once

#include "cgpui/charts/chart.hpp"
#include "cgpui/ui/runtime_diagnostics.hpp"

namespace native_plot {

// Use only with one plot and no other images. Glyph traffic can change independently,
// e.g. as the on-screen counters acquire new digits.
inline bool submitted(const cgpui::FrameStatistics& frame, std::size_t expected, std::size_t quads = 1) {
  if (!quads || quads > 24 || frame.present_count != 1 || frame.image_command_count != quads ||
      frame.skipped_command_count || !frame.renderer_frame) return false;
  const auto& r = *frame.renderer_frame;
  const auto& bytes = r.upload_bytes;
  return !r.timings.saturated && !bytes.saturated && !r.submitted_draws.saturated &&
         !r.planned_draws.saturated && !r.dropped_draws.saturated && !r.dropped_draws.total_count &&
         !r.dropped_resource_count && !r.unsupported_primitive_count && !r.missing_submission_resource_count &&
         r.planned_draws.image_count == quads && r.submitted_draws.image_count == quads &&
         r.work.exact_match() && r.work.planned_work == r.work.submitted_work &&
         r.work.submitted_work.upload_byte_count == bytes.total_byte_count &&
         bytes.image_byte_count == expected && bytes.total_byte_count >= expected &&
         bytes.total_byte_count - expected == bytes.glyph_atlas_byte_count;
}

inline bool payload(bool compact, std::size_t bytes, const cgpui::charts::Metrics& m) {
  const auto pixels = m.width * m.height;
  return compact ? bytes && !(bytes % 512) && bytes <= 3 * pixels : bytes == 4 * pixels;
}

} // namespace native_plot
