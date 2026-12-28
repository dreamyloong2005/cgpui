#pragma once

#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <utility>

namespace markdown_probe {

// One edit may cause multiple layouts before a successful present.
// Accumulate all of them, not just the final (often cached) pass.
struct ProbeView final : cgpui::View {
  struct Work {
    std::size_t passes = 0, projected = 0, measured = 0;
  };
  lab::markdown::Scene scene;

  Work take_work() { return std::exchange(work_, Work{}); }
  cgpui::AnyElement render(cgpui::ViewContext& cx) override {
    auto result = scene.render(cx);
    ++work_.passes;
    work_.projected += scene.workspace.projected_lines();
    work_.measured += scene.workspace.measured_table_cells();
    return result;
  }
  void paint(cgpui::PaintList& list, cgpui::Size viewport) override { scene.paint(list, viewport); }
  cgpui::EventResult handle_event(const cgpui::PlatformEvent& event, const cgpui::ViewContext& cx) override {
    return scene.handle_event(event, cx);
  }

 private:
  Work work_;
};

} // namespace markdown_probe
