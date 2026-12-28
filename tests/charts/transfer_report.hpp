#pragma once

#include "transfer_checks.hpp"
#include "cgpui/ui/observation/frame.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>

namespace charts_transfer {

struct Report {
  using Ns = std::uint64_t;
  struct Row {
    Ns elapsed, update;
    cgpui::UiTimings ui;
    cgpui::RendererFrameTimings renderer;
    std::size_t commands, batches, draws, requested, images, glyphs, image_commands;
  };
  std::array<Row, rounds> rows{};

  void record(std::size_t i, const cgpui::FrameSample& frame, Ns elapsed, Ns update, std::size_t requested) {
    const auto& r = *frame.statistics.renderer_frame;
    const auto& w = r.work.submitted_work;
    rows[i] = {elapsed, update, *frame.ui_timings, r.timings, w.command_count, w.batch_count, w.draw_count,
               requested, r.upload_bytes.image_byte_count, r.upload_bytes.glyph_atlas_byte_count,
               frame.statistics.image_command_count};
  }

  // Print only after the last measured frame. Keep raw observations so
  // tails and backend-specific CPU scopes are not lost in the summary.
  void print(bool metal, bool compact) const {
    std::size_t images = 0, glyphs = 0;
    for (std::size_t i = 0; i < rounds; ++i) {
      const auto& row = rows[i];
      const auto& t = row.renderer;
      images += row.images;
      glyphs += row.glyphs;
      std::cout << "charts.frame i=" << i << " elapsed_ns=" << row.elapsed << " update_ns=" << row.update
                << " build_ns=" << row.ui.build_ns << " layout_ns=" << row.ui.layout_ns
                << " paint_ns=" << row.ui.paint_ns << " submit_ns=" << row.ui.submit_ns
                << " renderer_ns=" << t.total_nanoseconds << " acquire_ns=" << t.image_acquisition_nanoseconds
                << " record_ns=" << t.command_recording_nanoseconds << " queue_ns=" << t.queue_submission_nanoseconds;
      if (!metal)
        std::cout << " pacing_ns=" << t.pacing_wait_nanoseconds << " prep_ns=" << t.resource_preparation_nanoseconds
                  << " present_ns=" << t.presentation_nanoseconds;
      if (compact) std::cout << " image_commands=" << row.image_commands;
      std::cout << " commands=" << row.commands << " batches=" << row.batches << " draws=" << row.draws
                << " requested=" << row.requested << " images=" << row.images << " glyphs=" << row.glyphs << '\n';
    }
    std::cout << "charts.summary images=" << images << " glyphs=" << glyphs;
    const auto stats = [&](std::string_view name, auto field) {
      std::array<Ns, rounds> v;
      std::ranges::transform(rows, v.begin(), field);
      std::ranges::sort(v);
      for (auto rank : {50, 95, 99})
        std::cout << ' ' << name << "_p" << rank << "_ns=" << v[(rounds * rank - 1) / 100];
    };
    stats("elapsed", &Row::elapsed);
    stats("build", [](const Row& r) { return r.ui.build_ns; });
    stats("submit", [](const Row& r) { return r.ui.submit_ns; });
    stats("renderer", [](const Row& r) { return r.renderer.total_nanoseconds; });
    if (!metal) stats("present", [](const Row& r) { return r.renderer.presentation_nanoseconds; });
    std::cout << " checks=ok\n";
  }
};

} // namespace charts_transfer
